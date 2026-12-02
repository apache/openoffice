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



#include "oox/core/mcealternatecontext.hxx"

#include <com/sun/star/xml/sax/XFastAttributeList.hpp>
#include <rtl/ustring.hxx>
#include "oox/token/tokens.hxx"
#include "oox/token/namespacemap.hxx"
#include "oox/core/fasttokenhandler.hxx"

namespace oox {
namespace core {

// ============================================================================

using namespace ::com::sun::star::lang;
using namespace ::com::sun::star::uno;
using namespace ::com::sun::star::xml::sax;

using ::rtl::OUString;

// ============================================================================

OOX_DLLPUBLIC MceAlternateContext::MceAlternateContext(
    const ::com::sun::star::uno::Reference<
        ::com::sun::star::xml::sax::XFastContextHandler >& xDelegate ) :
    mxDelegate( xDelegate ),
    meState( STATE_INITIAL ),
    mnNextChoiceIndex( 0 ),
    mnCurrentBranchIndex( -1 ),
    mbInFallback( false ),
    mbHasFallback( false ),
    mbInSelectedBranch( false ),
    maMarkupCompatNamespace(
        MceProcessor::getMarkupCompatNamespace() )
{
}

OOX_DLLPUBLIC MceAlternateContext::~MceAlternateContext()
{
}

// ----------------------------------------------------------------------------

void SAL_CALL MceAlternateContext::startFastElement(
    ::sal_Int32 Element,
    const ::com::sun::star::uno::Reference<
        ::com::sun::star::xml::sax::XFastAttributeList >& Attribs )
{
    // Push namespace declarations from this element onto the stack.
    // This must happen for ALL elements so that namespace resolution works
    // correctly for nested elements.
    pushNamespaces( Attribs );

    // Process mc:Ignorable attribute if present on this element.
    processIgnorableAttribute( Attribs );

    // Process mc:ProcessContent attribute if present on this element.
    processProcessContent( Attribs );

    if ( Element == XML_Choice )
    {
        // Entering a Choice branch
        mnCurrentBranchIndex = mnNextChoiceIndex;
        // Evaluate this Choice's Requires attribute
        implEvaluateChoice( Attribs );
        // If this Choice was selected, we are now inside the selected branch
        if ( maSelection.meResult == MceProcessor::BRANCH_CHOICE &&
             maSelection.mnChoiceIndex == mnCurrentBranchIndex )
        {
            mbInSelectedBranch = true;
        }
        // Choice element itself is not forwarded
        return;
    }
    if ( Element == XML_Fallback )
    {
        // Entering Fallback branch
        mbInFallback = true;
        mnCurrentBranchIndex = -1; // Fallback uses index -1
        if ( meState == STATE_INITIAL || meState == STATE_CHOICE_SCAN )
        {
            mbHasFallback = true;
            if ( meState == STATE_CHOICE_SCAN && maSelection.meResult == MceProcessor::BRANCH_NONE )
            {
                // No eligible Choice found, select Fallback
                maSelection.meResult = MceProcessor::BRANCH_FALLBACK;
                maSelection.mnChoiceIndex = -1;
                meState = STATE_FALLBACK_SELECTED;
                mbInSelectedBranch = true;
            }
        }
        // Fallback element itself is not forwarded
        return;
    }
    if ( Element == XML_AlternateContent )
    {
        // Nested AlternateContent: handled in createFastChildContext
        return;
    }

    // Non-MCE element: only forward if inside the selected branch
    if ( mbInSelectedBranch && mxDelegate.is() )
    {
        mxDelegate->startFastElement( Element, Attribs );
        return;
    }

    // Non-MCE element outside selected branch - discard
    // mc:ProcessContent does NOT override AlternateContent branch selection
    // It only applies to elements in ignorable namespaces within the selected branch
}

void SAL_CALL MceAlternateContext::startUnknownElement(
    const ::rtl::OUString& Namespace,
    const ::rtl::OUString& Name,
    const ::com::sun::star::uno::Reference<
        ::com::sun::star::xml::sax::XFastAttributeList >& Attribs )
{
    // Only forward if inside the selected branch
    if ( mbInSelectedBranch && mxDelegate.is() )
    {
        mxDelegate->startUnknownElement( Namespace, Name, Attribs );
        return;
    }

    // Element outside selected branch: completely suppressed
    // mc:Ignorable and mc:ProcessContent do NOT override AlternateContent branch selection
    // They only apply within the selected branch
}

void SAL_CALL MceAlternateContext::endFastElement( ::sal_Int32 Element )
{
    if ( Element == XML_AlternateContent )
    {
        meState = STATE_DONE;
        mbInSelectedBranch = false;
        mnCurrentBranchIndex = -1;
        mbInFallback = false;
        popNamespaces();
        return;
    }
    if ( Element == XML_Choice )
    {
        // Leaving a Choice branch
        mbInSelectedBranch = false;
        mnCurrentBranchIndex = -1;
        popNamespaces();
        return;
    }
    if ( Element == XML_Fallback )
    {
        // Leaving Fallback branch
        mbInSelectedBranch = false;
        mbInFallback = false;
        mnCurrentBranchIndex = -1;
        popNamespaces();
        return;
    }

    // Non-MCE element end: only forward if inside selected branch
    if ( mbInSelectedBranch && mxDelegate.is() )
        mxDelegate->endFastElement( Element );
}

void SAL_CALL MceAlternateContext::endUnknownElement(
    const ::rtl::OUString& Namespace,
    const ::rtl::OUString& Name )
{
    // Only forward if inside the selected branch
    if ( mbInSelectedBranch && mxDelegate.is() )
        mxDelegate->endUnknownElement( Namespace, Name );
}

// ----------------------------------------------------------------------------

::com::sun::star::uno::Reference<
    ::com::sun::star::xml::sax::XFastContextHandler > SAL_CALL
MceAlternateContext::createFastChildContext(
    ::sal_Int32 Element,
    const ::com::sun::star::uno::Reference<
        ::com::sun::star::xml::sax::XFastAttributeList >& Attribs )
{
    if ( Element == XML_AlternateContent )
    {
        // Nested AlternateContent: ONLY create if inside selected branch.
        // A nested AlternateContent in an unselected branch must not
        // independently select content and forward it to the delegate.
        if ( !mbInSelectedBranch )
            return ::com::sun::star::uno::Reference<
                ::com::sun::star::xml::sax::XFastContextHandler >();

        // Inside selected branch: create a new context.
        // Namespace declarations have already been pushed in startFastElement.
        MceAlternateContext* pMceCtx = new MceAlternateContext(
            mxDelegate );
        pMceCtx->maNamespaceStack = maNamespaceStack;  // inherit namespace stack
        pMceCtx->maIgnorableNamespaces = maIgnorableNamespaces;  // inherit ignorable namespaces
        pMceCtx->maProcessContentElements = maProcessContentElements;  // inherit process content
        pMceCtx->meState = STATE_INITIAL;
        pMceCtx->mnNextChoiceIndex = 0;
        pMceCtx->mnCurrentBranchIndex = -1;
        pMceCtx->mbInFallback = false;
        pMceCtx->mbHasFallback = false;
        pMceCtx->mbInSelectedBranch = false;
        pMceCtx->maSelection.meResult = MceProcessor::BRANCH_NONE;
        pMceCtx->maSelection.mnChoiceIndex = -1;

        return ::com::sun::star::uno::Reference<
            ::com::sun::star::xml::sax::XFastContextHandler >(
                static_cast< XFastContextHandler* >( pMceCtx ) );
    }

    // Non-MCE element inside selected branch - forward to delegate
    if ( mbInSelectedBranch && mxDelegate.is() )
        return mxDelegate->createFastChildContext( Element, Attribs );

    // Non-MCE element outside selected branch - suppress
    // mc:ProcessContent does NOT override AlternateContent branch selection
    return ::com::sun::star::uno::Reference<
        ::com::sun::star::xml::sax::XFastContextHandler >();
}

// ----------------------------------------------------------------------------

::com::sun::star::uno::Reference<
    ::com::sun::star::xml::sax::XFastContextHandler > SAL_CALL
MceAlternateContext::createUnknownChildContext(
    const ::rtl::OUString& Namespace,
    const ::rtl::OUString& Name,
    const ::com::sun::star::uno::Reference<
        ::com::sun::star::xml::sax::XFastAttributeList >& Attribs )
{
    // Only forward if inside the selected branch
    if ( mbInSelectedBranch && mxDelegate.is() )
        return mxDelegate->createUnknownChildContext( Namespace, Name, Attribs );

    // Unknown element outside selected branch: completely suppressed
    // mc:Ignorable and mc:ProcessContent do NOT override AlternateContent branch selection
    return ::com::sun::star::uno::Reference<
        ::com::sun::star::xml::sax::XFastContextHandler >();
}

void SAL_CALL MceAlternateContext::characters( const ::rtl::OUString& aChars )
{
    if ( mbInSelectedBranch && mxDelegate.is() )
        mxDelegate->characters( aChars );
}

// ----------------------------------------------------------------------------

void MceAlternateContext::pushNamespaces(
    const ::com::sun::star::uno::Reference<
        ::com::sun::star::xml::sax::XFastAttributeList >& rAttribs )
{
    ::rtl::OUString aRequires;
    std::vector< std::pair< ::rtl::OUString, ::rtl::OUString > > aMap =
        MceProcessor::extractNamespaceDeclarations( rAttribs, aRequires );
    maNamespaceStack.push_back( aMap );
}

void MceAlternateContext::popNamespaces()
{
    if ( !maNamespaceStack.empty() )
        maNamespaceStack.pop_back();
}

::rtl::OUString MceAlternateContext::resolvePrefix(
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

// ----------------------------------------------------------------------------

void MceAlternateContext::implEvaluateChoice(
    const ::com::sun::star::uno::Reference<
        ::com::sun::star::xml::sax::XFastAttributeList >& rAttribs )
{
    // Build prefix map from this Choice element's attributes, wrapped with
    // ancestor namespace declarations from the stack.
    ::rtl::OUString aRequires;
    std::vector< std::pair< ::rtl::OUString, ::rtl::OUString > > aPrefixMap =
        MceProcessor::extractNamespaceDeclarations( rAttribs, aRequires );

    // Add ancestor namespace declarations (current element's declarations
    // override ancestor declarations for the same prefix).
    for ( auto it = maNamespaceStack.rbegin(); it != maNamespaceStack.rend(); ++it )
    {
        for ( const auto& rPair : *it )
        {
            // Only add if not already present from a more local scope.
            bool bFound = false;
            for ( const auto& rExisting : aPrefixMap )
            {
                if ( rExisting.first == rPair.first )
                {
                    bFound = true;
                    break;
                }
            }
            if ( !bFound )
                aPrefixMap.push_back( rPair );
        }
    }

    if ( MceProcessor::isChoiceEligible( aRequires, aPrefixMap ) )
    {
        if ( maSelection.meResult == MceProcessor::BRANCH_NONE )
        {
            // First eligible Choice - record selection but don't set
            // mbInSelectedBranch yet; that happens in startFastElement
            // when we're actually inside the Choice element.
            maSelection.meResult = MceProcessor::BRANCH_CHOICE;
            maSelection.mnChoiceIndex = mnNextChoiceIndex;
            meState = STATE_CHOICE_SELECTED;
        }
        ++mnNextChoiceIndex;
    }
    else
    {
        ++mnNextChoiceIndex;
    }
}

// ----------------------------------------------------------------------------

::com::sun::star::uno::Reference<
    ::com::sun::star::xml::sax::XFastContextHandler > MceAlternateContext::implCreateNullContext()
{
    // Return a null context that discards all events.
    return ::com::sun::star::uno::Reference<
        ::com::sun::star::xml::sax::XFastContextHandler >();
}

bool MceAlternateContext::isIgnorableNamespace( const ::rtl::OUString& rNamespaceURI ) const
{
    for ( const auto& rNs : maIgnorableNamespaces )
    {
        if ( rNs == rNamespaceURI )
            return true;
    }
    return false;
}

bool MceAlternateContext::isProcessContentElement(
    const ::rtl::OUString& rNamespaceURI,
    const ::rtl::OUString& rLocalName ) const
{
    ::rtl::OUString aWildcardStar = ::rtl::OUString::createFromAscii( "*" );
    for ( const auto& rPair : maProcessContentElements )
    {
        const ::rtl::OUString& rStoredNS = rPair.first;
        const ::rtl::OUString& rStoredLocal = rPair.second;

        // Exact match
        if ( rStoredNS == rNamespaceURI && rStoredLocal == rLocalName )
            return true;

        // Wildcard: prefix:* (all elements in namespace)
        if ( rStoredLocal == aWildcardStar && rStoredNS == rNamespaceURI )
            return true;

        // Wildcard: *:localName (all elements with this local name)
        if ( rStoredNS == aWildcardStar && rStoredLocal == rLocalName )
            return true;

        // Wildcard: *:* (all elements)
        if ( rStoredNS == aWildcardStar && rStoredLocal == aWildcardStar )
            return true;
    }
    return false;
}

std::vector< ::rtl::OUString > MceAlternateContext::resolvePrefixList(
    const ::rtl::OUString& rRequires ) const
{
    std::vector< ::rtl::OUString > aResult;
    sal_Int32 nPos = 0;
    sal_Int32 nLen = rRequires.getLength();
    while ( nPos < nLen )
    {
        while ( nPos < nLen && (rRequires[ nPos ] == ' ' || rRequires[ nPos ] == '\t' ||
                                rRequires[ nPos ] == '\r' || rRequires[ nPos ] == '\n') )
            ++nPos;
        if ( nPos >= nLen )
            break;

        sal_Int32 nStart = nPos;
        while ( nPos < nLen && (rRequires[ nPos ] != ' ' && rRequires[ nPos ] != '\t' &&
                                rRequires[ nPos ] != '\r' && rRequires[ nPos ] != '\n') )
            ++nPos;
        ::rtl::OUString aPrefix = rRequires.copy( nStart, nPos - nStart );
        ::rtl::OUString aNamespaceURI = resolvePrefix( aPrefix );
        if ( aNamespaceURI.getLength() > 0 )
            aResult.push_back( aNamespaceURI );
    }
    return aResult;
}

void MceAlternateContext::processIgnorableAttribute(
    const ::com::sun::star::uno::Reference<
        ::com::sun::star::xml::sax::XFastAttributeList >& rAttribs )
{
    if ( !rAttribs.is() )
        return;

    try
    {
        ::com::sun::star::uno::Sequence< ::com::sun::star::xml::Attribute > aAttrs =
            rAttribs->getUnknownAttributes();

        for ( sal_Int32 i = 0; i < aAttrs.getLength(); ++i )
        {
            const ::com::sun::star::xml::Attribute& rAttr = aAttrs[i];

            if ( rAttr.Name.equalsAsciiL( "Ignorable", 9 ) )
            {
                ::rtl::OUString aValue = rAttr.Value;
                std::vector< ::rtl::OUString > aPrefixes =
                    resolvePrefixList( aValue );
                for ( const auto& rNs : aPrefixes )
                {
                    // Only add if not already present.
                    bool bFound = false;
                    for ( const auto& rExisting : maIgnorableNamespaces )
                    {
                        if ( rExisting == rNs )
                        {
                            bFound = true;
                            break;
                        }
                    }
                    if ( !bFound )
                        maIgnorableNamespaces.push_back( rNs );
                }
            }
        }
    }
    catch ( ... )
    {
        // getUnknownAttributes() may throw if not supported
    }
}

void MceAlternateContext::processProcessContent(
    const ::com::sun::star::uno::Reference<
        ::com::sun::star::xml::sax::XFastAttributeList >& rAttribs )
{
    if ( !rAttribs.is() )
        return;

    try
    {
        ::com::sun::star::uno::Sequence< ::com::sun::star::xml::Attribute > aAttrs =
            rAttribs->getUnknownAttributes();

        for ( sal_Int32 i = 0; i < aAttrs.getLength(); ++i )
        {
            const ::com::sun::star::xml::Attribute& rAttr = aAttrs[i];

            if ( rAttr.Name.equalsAsciiL( "ProcessContent", 13 ) )
            {
                ::rtl::OUString aValue = rAttr.Value;
                sal_Int32 nPos = 0;
                sal_Int32 nLen = aValue.getLength();
                while ( nPos < nLen )
                {
                    while ( nPos < nLen && (aValue[ nPos ] == ' ' || aValue[ nPos ] == '\t' ||
                                            aValue[ nPos ] == '\r' || aValue[ nPos ] == '\n') )
                        ++nPos;
                    if ( nPos >= nLen )
                        break;

                    sal_Int32 nStart = nPos;
                    while ( nPos < nLen && (aValue[ nPos ] != ' ' && aValue[ nPos ] != '\t' &&
                                            aValue[ nPos ] != '\r' && aValue[ nPos ] != '\n') )
                        ++nPos;
                    ::rtl::OUString aQName = aValue.copy( nStart, nPos - nStart );

                    // Split QName into prefix and local name, supporting wildcards.
                    // Wildcard forms: prefix:*, *:localName, *:*
                    ::rtl::OUString aPrefix;
                    ::rtl::OUString aLocalName;
                    sal_Int32 nColon = aQName.indexOf( ':' );
                    if ( nColon >= 0 )
                    {
                        aPrefix = aQName.copy( 0, nColon );
                        aLocalName = aQName.copy( nColon + 1, aQName.getLength() - nColon - 1 );
                    }
                    else
                    {
                        // No prefix - treat as *:localName (all namespaces with this local name)
                        aPrefix = ::rtl::OUString::createFromAscii( "*" );
                        aLocalName = aQName;
                    }

                    // Handle wildcard prefix "*"
                    ::rtl::OUString aNamespaceURI;
                    ::rtl::OUString aWildcardStar = ::rtl::OUString::createFromAscii( "*" );
                    if ( aPrefix == aWildcardStar )
                    {
                        aNamespaceURI = aWildcardStar; // Wildcard namespace
                    }
                    else
                    {
                        // Resolve prefix to namespace URI.
                        aNamespaceURI = resolvePrefix( aPrefix );
                        if ( aNamespaceURI.getLength() == 0 )
                            continue; // Unresolvable prefix, skip
                    }

                    // Handle wildcard local name "*"
                    if ( aLocalName == aWildcardStar )
                        aLocalName = aWildcardStar;

                    // Only add if not already present.
                    bool bFound = false;
                    for ( const auto& rExisting : maProcessContentElements )
                    {
                        if ( rExisting.first == aNamespaceURI &&
                             rExisting.second == aLocalName )
                        {
                            bFound = true;
                            break;
                        }
                    }
                    if ( !bFound )
                        maProcessContentElements.push_back(
                            std::make_pair( aNamespaceURI, aLocalName ) );
                }
            }
        }
    }
    catch ( ... )
    {
        // getUnknownAttributes() may throw if not supported
    }
}

// ----------------------------------------------------------------------------

// Helper to get the namespace URI for a fast token.
::rtl::OUString MceAlternateContext::getNamespaceForToken( sal_Int32 nToken ) const
{
    const ::oox::NamespaceMap& rMap = ::oox::StaticNamespaceMap::get();
    ::oox::NamespaceMap::const_iterator it = rMap.find( nToken );
    if ( it != rMap.end() )
        return it->second;
    return ::rtl::OUString();
}

// Helper to get the local name for a fast token.
::rtl::OUString MceAlternateContext::getLocalNameForToken( sal_Int32 nToken ) const
{
    ::oox::core::FastTokenHandler aHandler;
    return aHandler.getIdentifier( nToken );
}

// ----------------------------------------------------------------------------

} // namespace core
} // namespace oox