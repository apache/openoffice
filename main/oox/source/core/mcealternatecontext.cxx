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

#include <algorithm>
#include <cstdarg>
#include <com/sun/star/xml/sax/XFastAttributeList.hpp>
#include <rtl/ustring.hxx>
#include "oox/token/tokens.hxx"
#include "oox/token/namespacemap.hxx"
#include "oox/core/fasttokenhandler.hxx"
#include <cstdio>
#include <cstdlib>

// Forward declaration for diagnostic functions
namespace oox { namespace core { class MceAlternateContext; } }

// ============================================================================
// Diagnostic tracing for MCE callback router - forward declarations
// Enabled by setting environment variable MCE_DIAGNOSTICS=1
// ============================================================================

namespace mce_diag {

bool isEnabled();
void trace(const char* pFormat, ...);
void traceContext(const char* pLabel, oox::core::MceAlternateContext const* pCtx);
void traceNsStack(const char* pLabel, oox::core::MceAlternateContext const* pCtx);

} // namespace mce_diag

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
    maSelection{ MceProcessor::BRANCH_NONE, -1 },
    mnNextChoiceIndex( 0 ),
    mnCurrentChoiceIndex( -1 ),
    meCurrentWrapper( WR_NONE ),
    mbInFallback( false ),
    mbHasFallback( false ),
    mbInSelectedBranch( false ),
    mbSelectionMade( false ),
    maMarkupCompatNamespace(
        MceProcessor::getMarkupCompatNamespace() ),
    mnMarkupCompatNamespaceToken( 0 )
{
    // Default to DrawingML only (conservative, matches original behavior)
    maSupportedNamespaces.push_back(
        ::rtl::OUString::createFromAscii(
            "http://schemas.openxmlformats.org/drawingml/2006/main" ) );

    // Diagnostic: MCE context construction
    MceAlternateContext::trace("[MCE] CONSTRUCTOR: this=%p, delegate=%p, diagsEnabled=%d, nsStackDepth=%zu",
        static_cast<void*>(this),
        mxDelegate.is() ? static_cast<void*>(mxDelegate.get()) : nullptr,
        MceAlternateContext::isDiagnosticsEnabled() ? 1 : 0,
        maNamespaceStack.size());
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
    MceAlternateContext::trace("[MCE] startFastElement: Element=%d, meCurrentWrapper=%d, mbInSelectedBranch=%d, this=%p",
        static_cast<int>(Element), static_cast<int>(meCurrentWrapper), mbInSelectedBranch ? 1 : 0, static_cast<void*>(this));

    // Process mc:Ignorable attribute if present on this element.
    processIgnorableAttribute( Attribs );

    // Process mc:ProcessContent attribute if present on this element.
    processProcessContent( Attribs );

    // Choice, Fallback, and AlternateContent are handled in createFastChildContext
    // which returns 'this' for those elements. Their startFastElement is a no-op
    // for the wrapper element itself (not forwarded to delegate).
    if ( isMceElement( Element, XML_Choice ) || isMceElement( Element, XML_Fallback ) || isMceElement( Element, XML_AlternateContent ) )
    {
        MceAlternateContext::trace("[MCE] startFastElement: MCE wrapper (Choice/Fallback/AlternateContent) - no delegate forward");
        return;
    }

    // Non-MCE element: only forward if inside the selected branch
    if ( mbInSelectedBranch && mxDelegate.is() )
    {
        MceAlternateContext::trace("[MCE] startFastElement: FORWARDING to delegate, Element=%d", static_cast<int>(Element));
        mxDelegate->startFastElement( Element, Attribs );
        return;
    }

    // Non-MCE element outside selected branch - discard
    // mc:ProcessContent does NOT override AlternateContent branch selection
    // It only applies to elements in ignorable namespaces within the selected branch
    MceAlternateContext::trace("[MCE] startFastElement: SUPPRESSED (outside selected branch), Element=%d", static_cast<int>(Element));
}

void SAL_CALL MceAlternateContext::startUnknownElement(
    const ::rtl::OUString& Namespace,
    const ::rtl::OUString& Name,
    const ::com::sun::star::uno::Reference<
        ::com::sun::star::xml::sax::XFastAttributeList >& Attribs )
{
    MceAlternateContext::trace("[MCE] startUnknownElement: ns='%s', name='%s', mbInSelectedBranch=%d, this=%p",
        ::rtl::OUStringToOString(Namespace, RTL_TEXTENCODING_UTF8).getStr(),
        ::rtl::OUStringToOString(Name, RTL_TEXTENCODING_UTF8).getStr(),
        mbInSelectedBranch ? 1 : 0, static_cast<void*>(this));

    // Only forward if inside the selected branch
    if ( mbInSelectedBranch && mxDelegate.is() )
    {
        MceAlternateContext::trace("[MCE] startUnknownElement: FORWARDING to delegate");
        mxDelegate->startUnknownElement( Namespace, Name, Attribs );
        return;
    }

    // Element outside selected branch: completely suppressed
    // mc:Ignorable and mc:ProcessContent do NOT override AlternateContent branch selection
    // They only apply within the selected branch
    MceAlternateContext::trace("[MCE] startUnknownElement: SUPPRESSED (outside selected branch)");
}

void SAL_CALL MceAlternateContext::endFastElement( ::sal_Int32 Element )
{
    MceAlternateContext::trace("[MCE] endFastElement: Element=%d, meCurrentWrapper=%d, mbInSelectedBranch=%d, mbSelectionMade=%d, this=%p",
        static_cast<int>(Element), static_cast<int>(meCurrentWrapper), mbInSelectedBranch ? 1 : 0, mbSelectionMade ? 1 : 0, static_cast<void*>(this));

    if ( isMceElement( Element, XML_AlternateContent ) )
    {
        MceAlternateContext::trace("[MCE] endFastElement(AlternateContent): STATE_DONE, clearing forwarding, this=%p", static_cast<void*>(this));
        meState = STATE_DONE;
        mbInSelectedBranch = false;
        mnCurrentChoiceIndex = -1;
        meCurrentWrapper = WR_NONE;
        mbInFallback = false;
        popNamespaces();
        MceAlternateContext::traceContext("[MCE] endFastElement(AlternateContent) AFTER", this);
        return;
    }
    if ( isMceElement( Element, XML_Choice ) )
    {
        // Leaving a Choice branch
        bool wasSelected = ( meCurrentWrapper == WR_CHOICE && mnCurrentChoiceIndex == maSelection.mnChoiceIndex );
        MceAlternateContext::trace("[MCE] endFastElement(Choice): wasSelected=%d, mnCurrentChoiceIndex=%d, maSelection.mnChoiceIndex=%d, mbInSelectedBranch=%d",
            wasSelected ? 1 : 0, static_cast<int>(mnCurrentChoiceIndex), static_cast<int>(maSelection.mnChoiceIndex), mbInSelectedBranch ? 1 : 0);
        if ( wasSelected )
        {
            mbInSelectedBranch = false;
            MceAlternateContext::trace("[MCE] endFastElement(Choice): Selected Choice ended -> mbInSelectedBranch=false");
        }
        meCurrentWrapper = WR_NONE;
        mnCurrentChoiceIndex = -1;
        popNamespaces();
        MceAlternateContext::traceContext("[MCE] endFastElement(Choice) AFTER", this);
        return;
    }
    if ( isMceElement( Element, XML_Fallback ) )
    {
        // Leaving Fallback branch
        MceAlternateContext::trace("[MCE] endFastElement(Fallback): clearing forwarding, mbInSelectedBranch=%d, mbInFallback=%d", mbInSelectedBranch ? 1 : 0, mbInFallback ? 1 : 0);
        mbInSelectedBranch = false;
        mbInFallback = false;
        meCurrentWrapper = WR_NONE;
        mnCurrentChoiceIndex = -1;
        popNamespaces();
        MceAlternateContext::traceContext("[MCE] endFastElement(Fallback) AFTER", this);
        return;
    }

    // Non-MCE element end: only forward if inside selected branch
    if ( mbInSelectedBranch && mxDelegate.is() )
    {
        MceAlternateContext::trace("[MCE] endFastElement: FORWARDING to delegate, Element=%d", static_cast<int>(Element));
        mxDelegate->endFastElement( Element );
    }
    else
    {
        MceAlternateContext::trace("[MCE] endFastElement: SUPPRESSED (outside selected branch), Element=%d", static_cast<int>(Element));
    }
}

void SAL_CALL MceAlternateContext::endUnknownElement(
    const ::rtl::OUString& Namespace,
    const ::rtl::OUString& Name )
{
    MceAlternateContext::trace("[MCE] endUnknownElement: ns='%s', name='%s', mbInSelectedBranch=%d, this=%p",
        ::rtl::OUStringToOString(Namespace, RTL_TEXTENCODING_UTF8).getStr(),
        ::rtl::OUStringToOString(Name, RTL_TEXTENCODING_UTF8).getStr(),
        mbInSelectedBranch ? 1 : 0, static_cast<void*>(this));

    // Only forward if inside the selected branch
    if ( mbInSelectedBranch && mxDelegate.is() )
    {
        MceAlternateContext::trace("[MCE] endUnknownElement: FORWARDING to delegate");
        mxDelegate->endUnknownElement( Namespace, Name );
    }
    else
    {
        MceAlternateContext::trace("[MCE] endUnknownElement: SUPPRESSED (outside selected branch)");
    }
}

// ----------------------------------------------------------------------------

::com::sun::star::uno::Reference<
    ::com::sun::star::xml::sax::XFastContextHandler > SAL_CALL
MceAlternateContext::createFastChildContext(
    ::sal_Int32 Element,
    const ::com::sun::star::uno::Reference<
        ::com::sun::star::xml::sax::XFastAttributeList >& Attribs )
{
    // Push namespace declarations for all elements we handle directly
    // so that Requires/Ignorable/ProcessContent prefix resolution works.
    if ( isMceElement( Element, XML_AlternateContent ) || isMceElement( Element, XML_Choice ) || isMceElement( Element, XML_Fallback ) )
    {
        pushNamespaces( Attribs );
    }

    if ( isMceElement( Element, XML_AlternateContent ) )
    {
        MceAlternateContext::trace("[MCE] createFastChildContext(AlternateContent): mbInSelectedBranch=%d, this=%p",
            mbInSelectedBranch ? 1 : 0, static_cast<void*>(this));
        MceAlternateContext::traceContext("[MCE] createFastChildContext(AlternateContent) parent", this);

        // Nested AlternateContent: ONLY create if inside selected branch.
        // A nested AlternateContent in an unselected branch must not
        // independently select content and forward it to the delegate.
        if ( !mbInSelectedBranch )
        {
            MceAlternateContext::trace("[MCE] createFastChildContext(AlternateContent): SUPPRESSED (parent not in selected branch)");
            return ::com::sun::star::uno::Reference<
                ::com::sun::star::xml::sax::XFastContextHandler >();
        }

        // Inside selected branch: create a new context with fresh selection state
        // but inherited forwarding state and namespace/ignorable/processContent context.
        MceAlternateContext* pMceCtx = new MceAlternateContext( mxDelegate );
        pMceCtx->mnMarkupCompatNamespaceToken = mnMarkupCompatNamespaceToken;
        pMceCtx->maNamespaceStack = maNamespaceStack;           // inherit namespace stack
        pMceCtx->maIgnorableNamespaces = maIgnorableNamespaces; // inherit ignorable namespaces
        pMceCtx->maProcessContentElements = maProcessContentElements; // inherit process content
        pMceCtx->maSupportedNamespaces = maSupportedNamespaces; // inherit supported namespaces
        // FRESH selection state for nested context:
        pMceCtx->meState = STATE_INITIAL;
        pMceCtx->mnNextChoiceIndex = 0;
        pMceCtx->mnCurrentChoiceIndex = -1;
        pMceCtx->meCurrentWrapper = WR_NONE;
        pMceCtx->mbInFallback = false;
        pMceCtx->mbHasFallback = false;
        pMceCtx->mbInSelectedBranch = false;
        pMceCtx->mbSelectionMade = false;
        pMceCtx->maSelection.meResult = MceProcessor::BRANCH_NONE;
        pMceCtx->maSelection.mnChoiceIndex = -1;

        MceAlternateContext::trace("[MCE] createFastChildContext(AlternateContent): NESTED CONTEXT CREATED parent=%p child=%p inheritedInSelBranch=%d",
            static_cast<void*>(this), static_cast<void*>(pMceCtx), mbInSelectedBranch ? 1 : 0);
        MceAlternateContext::traceContext("[MCE] createFastChildContext(AlternateContent) nested", pMceCtx);

        // Convert via OWeakObject + UNO_QUERY (production pattern; see
        // FragmentHandler) so the returned interface reference is properly
        // initialized for this WeakImplHelper1-based handler.
        Reference< XInterface > xInt(
            static_cast< ::cppu::OWeakObject* >( pMceCtx ), UNO_SET_THROW );
        return Reference< XFastContextHandler >( xInt, UNO_QUERY );
    }

    if ( isMceElement( Element, XML_Choice ) )
    {
        MceAlternateContext::trace("[MCE] createFastChildContext(Choice): mnNextChoiceIndex=%d, mbSelectionMade=%d, mbInSelectedBranch=%d, this=%p",
            static_cast<int>(mnNextChoiceIndex), mbSelectionMade ? 1 : 0, mbInSelectedBranch ? 1 : 0, static_cast<void*>(this));
        MceAlternateContext::traceContext("[MCE] createFastChildContext(Choice) BEFORE", this);

        // Entering a Choice branch: track which Choice index this is
        mnCurrentChoiceIndex = mnNextChoiceIndex;
        meCurrentWrapper = WR_CHOICE;

        // Evaluate this Choice's Requires attribute
        implEvaluateChoice( Attribs );

        // Determine if this Choice is the selected one
        bool selected = ( maSelection.meResult == MceProcessor::BRANCH_CHOICE &&
                          maSelection.mnChoiceIndex == mnCurrentChoiceIndex );
        if ( selected )
        {
            mbInSelectedBranch = true;
            mbSelectionMade = true;
            MceAlternateContext::trace("[MCE] createFastChildContext(Choice): Choice index=%d SELECTED -> mbInSelectedBranch=true, mbSelectionMade=true",
                static_cast<int>(mnCurrentChoiceIndex));
        }
        else
        {
            MceAlternateContext::trace("[MCE] createFastChildContext(Choice): Choice index=%d NOT SELECTED (selected=%d, maSelection=(%d,%d))",
                static_cast<int>(mnCurrentChoiceIndex), selected ? 1 : 0,
                static_cast<int>(maSelection.meResult), static_cast<int>(maSelection.mnChoiceIndex));
        }

        // Update state machine
        if ( meState == STATE_INITIAL )
            meState = STATE_CHOICE_SCAN;
        if ( selected )
            meState = STATE_CHOICE_SELECTED;

        // Return THIS context to handle the Choice element and its content
        MceAlternateContext::traceContext("[MCE] createFastChildContext(Choice) AFTER", this);
        MceAlternateContext::trace("[MCE] createFastChildContext(Choice): RETURNING this=%p", static_cast<void*>(this));
        Reference< XInterface > xInt(
            static_cast< ::cppu::OWeakObject* >( this ), UNO_SET_THROW );
        return Reference< XFastContextHandler >( xInt, UNO_QUERY );
    }

    if ( isMceElement( Element, XML_Fallback ) )
    {
        MceAlternateContext::trace("[MCE] createFastChildContext(Fallback): mbSelectionMade=%d, mbInSelectedBranch=%d, this=%p",
            mbSelectionMade ? 1 : 0, mbInSelectedBranch ? 1 : 0, static_cast<void*>(this));
        MceAlternateContext::traceContext("[MCE] createFastChildContext(Fallback) BEFORE", this);

        // Entering Fallback branch
        meCurrentWrapper = WR_FALLBACK;
        mnCurrentChoiceIndex = -1;
        mbInFallback = true;

        // Select Fallback only if no Choice was eligible
        if ( !mbSelectionMade )
        {
            maSelection.meResult = MceProcessor::BRANCH_FALLBACK;
            maSelection.mnChoiceIndex = -1;
            mbInSelectedBranch = true;
            mbSelectionMade = true;
            meState = STATE_FALLBACK_SELECTED;
            MceAlternateContext::trace("[MCE] createFastChildContext(Fallback): FALLBACK SELECTED (no prior eligible Choice)");
        }
        else
        {
            mbInSelectedBranch = false;
            MceAlternateContext::trace("[MCE] createFastChildContext(Fallback): FALLBACK REJECTED (mbSelectionMade=true)");
        }

        // Return THIS context to handle the Fallback element and its content
        MceAlternateContext::traceContext("[MCE] createFastChildContext(Fallback) AFTER", this);
        MceAlternateContext::trace("[MCE] createFastChildContext(Fallback): RETURNING this=%p", static_cast<void*>(this));
        Reference< XInterface > xInt(
            static_cast< ::cppu::OWeakObject* >( this ), UNO_SET_THROW );
        return Reference< XFastContextHandler >( xInt, UNO_QUERY );
    }

    // Non-MCE element: forward to delegate only if inside selected branch
    if ( mbInSelectedBranch && mxDelegate.is() )
    {
        MceAlternateContext::trace("[MCE] createFastChildContext(non-MCE): FORWARDING to delegate, Element token=%d, this=%p",
            static_cast<int>(Element), static_cast<void*>(this));
        Reference< XFastContextHandler > xChild = mxDelegate->createFastChildContext( Element, Attribs );
        MceAlternateContext::trace("[MCE] createFastChildContext(non-MCE): Delegate returned child=%p",
            xChild.is() ? static_cast<void*>(xChild.get()) : nullptr);
        return xChild;
    }

    // Non-MCE element outside selected branch - suppress
    // mc:ProcessContent does NOT override AlternateContent branch selection
    MceAlternateContext::trace("[MCE] createFastChildContext(non-MCE): SUPPRESSED (mbInSelectedBranch=%d, delegate=%p)",
        mbInSelectedBranch ? 1 : 0, mxDelegate.is() ? static_cast<void*>(mxDelegate.get()) : nullptr);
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
    MceAlternateContext::trace("[MCE] createUnknownChildContext: ns='%s', name='%s', mbInSelectedBranch=%d, this=%p",
        ::rtl::OUStringToOString(Namespace, RTL_TEXTENCODING_UTF8).getStr(),
        ::rtl::OUStringToOString(Name, RTL_TEXTENCODING_UTF8).getStr(),
        mbInSelectedBranch ? 1 : 0, static_cast<void*>(this));

    // Only forward if inside the selected branch
    if ( mbInSelectedBranch && mxDelegate.is() )
    {
        MceAlternateContext::trace("[MCE] createUnknownChildContext: FORWARDING to delegate");
        Reference< XFastContextHandler > xChild = mxDelegate->createUnknownChildContext( Namespace, Name, Attribs );
        MceAlternateContext::trace("[MCE] createUnknownChildContext: Delegate returned child=%p",
            xChild.is() ? static_cast<void*>(xChild.get()) : nullptr);
        return xChild;
    }

    // Unknown element outside selected branch: completely suppressed
    // mc:Ignorable and mc:ProcessContent do NOT override AlternateContent branch selection
    MceAlternateContext::trace("[MCE] createUnknownChildContext: SUPPRESSED (outside selected branch)");
    return ::com::sun::star::uno::Reference<
        ::com::sun::star::xml::sax::XFastContextHandler >();
}

void SAL_CALL MceAlternateContext::characters( const ::rtl::OUString& aChars )
{
    MceAlternateContext::trace("[MCE] characters: len=%d, mbInSelectedBranch=%d, this=%p",
        static_cast<int>(aChars.getLength()), mbInSelectedBranch ? 1 : 0, static_cast<void*>(this));

    if ( mbInSelectedBranch && mxDelegate.is() )
    {
    MceAlternateContext::trace("[MCE] characters: FORWARDING to delegate, text='%s'",
        ::rtl::OUStringToOString(aChars, RTL_TEXTENCODING_UTF8).getStr());
        mxDelegate->characters( aChars );
    }
    else
    {
        MceAlternateContext::trace("[MCE] characters: SUPPRESSED (outside selected branch)");
    }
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
    MceAlternateContext::traceContext("[MCE] implEvaluateChoice ENTER", this);
    MceAlternateContext::traceNsStack("[MCE] implEvaluateChoice nsStack", this);

    // Build prefix map from this Choice element's attributes, wrapped with
    // ancestor namespace declarations from the stack.
    ::rtl::OUString aRequires;
    std::vector< std::pair< ::rtl::OUString, ::rtl::OUString > > aPrefixMap =
        MceProcessor::extractNamespaceDeclarations( rAttribs, aRequires );

    MceAlternateContext::trace("[MCE] implEvaluateChoice: Requires='%s'", ::rtl::OUStringToOString(aRequires, RTL_TEXTENCODING_UTF8).getStr());
    MceAlternateContext::trace("[MCE] implEvaluateChoice: Choice element's own xmlns declarations=%zu",
        aPrefixMap.size());
    for (const auto& rPair : aPrefixMap) {
        ::rtl::OString prefix = ::rtl::OUStringToOString(rPair.first, RTL_TEXTENCODING_UTF8);
        ::rtl::OString uri = ::rtl::OUStringToOString(rPair.second, RTL_TEXTENCODING_UTF8);
        MceAlternateContext::trace("  own xmlns: prefix='%s' uri='%s'",
            prefix.getStr(), uri.getStr());
    }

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

    MceAlternateContext::trace("[MCE] implEvaluateChoice: Full prefix map after adding ancestors=%zu entries",
        aPrefixMap.size());
    for (const auto& rPair : aPrefixMap) {
        ::rtl::OString prefix = ::rtl::OUStringToOString(rPair.first, RTL_TEXTENCODING_UTF8);
        ::rtl::OString uri = ::rtl::OUStringToOString(rPair.second, RTL_TEXTENCODING_UTF8);
        MceAlternateContext::trace("  prefix='%s' uri='%s'",
            prefix.getStr(), uri.getStr());
    }

    // Evaluate eligibility: all required prefixes must resolve to supported namespaces.
    bool bEligible = true;
    if ( aRequires.getLength() > 0 )
    {
        // Split by whitespace and resolve each prefix
        sal_Int32 nPos = 0;
        sal_Int32 nLen = aRequires.getLength();
        while ( nPos < nLen && bEligible )
        {
            // Skip whitespace
            while ( nPos < nLen && (aRequires[ nPos ] == ' ' || aRequires[ nPos ] == '\t' ||
                                    aRequires[ nPos ] == '\r' || aRequires[ nPos ] == '\n') )
                ++nPos;
            if ( nPos >= nLen )
                break;

            // Extract prefix token
            sal_Int32 nStart = nPos;
            while ( nPos < nLen && (aRequires[ nPos ] != ' ' && aRequires[ nPos ] != '\t' &&
                                    aRequires[ nPos ] != '\r' && aRequires[ nPos ] != '\n') )
                ++nPos;
            ::rtl::OUString aPrefix = aRequires.copy( nStart, nPos - nStart );

            ::rtl::OUString aNamespaceURI;
            for ( const auto& rPair : aPrefixMap )
            {
                if ( rPair.first.equals( aPrefix ) )
                {
                    aNamespaceURI = rPair.second;
                    break;
                }
            }
            ::rtl::OString prefix = ::rtl::OUStringToOString(aPrefix, RTL_TEXTENCODING_UTF8);
            ::rtl::OString uri = ::rtl::OUStringToOString(aNamespaceURI, RTL_TEXTENCODING_UTF8);
            MceAlternateContext::trace("[MCE] implEvaluateChoice: Requires prefix='%s' resolved to uri='%s'",
                prefix.getStr(), uri.getStr());

            if ( aNamespaceURI.getLength() == 0 )
            {
                MceAlternateContext::trace("[MCE] implEvaluateChoice: Prefix '%s' UNRESOLVED -> ineligible",
                    prefix.getStr());
                bEligible = false; // Unresolved prefix - not eligible
            }
            else if ( !isNamespaceSupported( aNamespaceURI ) )
            {
                MceAlternateContext::trace("[MCE] implEvaluateChoice: Namespace '%s' UNSUPPORTED -> ineligible",
                    uri.getStr());
                bEligible = false; // Unsupported namespace - not eligible
            }
            else
            {
                MceAlternateContext::trace("[MCE] implEvaluateChoice: Namespace '%s' SUPPORTED",
                    uri.getStr());
            }
        }
    }
    // Empty Requires means no requirements - always eligible per ECMA-376 §15.2.2

    MceAlternateContext::trace("[MCE] implEvaluateChoice: bEligible=%d, mnNextChoiceIndex=%d, maSelection=(%d,%d), mbSelectionMade=%d",
        bEligible ? 1 : 0,
        static_cast<int>(mnNextChoiceIndex),
        static_cast<int>(maSelection.meResult),
        static_cast<int>(maSelection.mnChoiceIndex),
        mbSelectionMade ? 1 : 0);

    if ( bEligible )
    {
        if ( maSelection.meResult == MceProcessor::BRANCH_NONE )
        {
            // First eligible Choice - record selection
            maSelection.meResult = MceProcessor::BRANCH_CHOICE;
            maSelection.mnChoiceIndex = mnNextChoiceIndex;
            meState = STATE_CHOICE_SELECTED;
            MceAlternateContext::trace("[MCE] implEvaluateChoice: FIRST ELIGIBLE Choice selected at index=%d",
                static_cast<int>(mnNextChoiceIndex));
        }
        else
        {
            MceAlternateContext::trace("[MCE] implEvaluateChoice: Eligible Choice at index=%d IGNORED (already selected index=%d)",
                static_cast<int>(mnNextChoiceIndex), static_cast<int>(maSelection.mnChoiceIndex));
        }
        ++mnNextChoiceIndex;
    }
    else
    {
        MceAlternateContext::trace("[MCE] implEvaluateChoice: Choice at index=%d INELIGIBLE",
            static_cast<int>(mnNextChoiceIndex));
        ++mnNextChoiceIndex;
    }

    MceAlternateContext::traceContext("[MCE] implEvaluateChoice EXIT", this);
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

    /** Returns the local name for a fast token, or empty if unknown. */
    ::rtl::OUString MceAlternateContext::getLocalNameForToken( sal_Int32 nToken ) const
    {
        ::oox::core::FastTokenHandler aHandler;
        return aHandler.getIdentifier( nToken );
    }

    // ----------------------------------------------------------------------------

    void MceAlternateContext::initNamespaceStack(
        const std::vector< std::vector< std::pair< ::rtl::OUString, ::rtl::OUString > > >& rNamespaceStack )
    {
        maNamespaceStack = rNamespaceStack;
    }

    void MceAlternateContext::setSupportedNamespaces(
        const std::vector< ::rtl::OUString >& rNamespaces )
    {
        maSupportedNamespaces = rNamespaces;
    }

    bool MceAlternateContext::isNamespaceSupported(
        const ::rtl::OUString& rNamespaceURI ) const
    {
        return (std::find( maSupportedNamespaces.begin(),
                           maSupportedNamespaces.end(),
                           rNamespaceURI ) != maSupportedNamespaces.end());
    }

    void MceAlternateContext::setMarkupCompatNamespaceToken(
        ::sal_Int32 nNamespaceToken )
    {
        mnMarkupCompatNamespaceToken = nNamespaceToken;
    }

    bool MceAlternateContext::isMceElement(
        ::sal_Int32 nElement, ::sal_Int32 nLocalToken ) const
    {
        return nElement == (mnMarkupCompatNamespaceToken | nLocalToken);
    }

    // ----------------------------------------------------------------------------

} // namespace core
} // namespace oox

// ============================================================================
// Diagnostic tracing implementations (static member functions)
// ============================================================================

namespace oox {
namespace core {

bool MceAlternateContext::isDiagnosticsEnabled()
{
    static bool const bEnabled = (std::getenv("MCE_DIAGNOSTICS") != nullptr);
    return bEnabled;
}

bool MceAlternateContext::isDiagnosticsEnabledPublic()
{
    return isDiagnosticsEnabled();
}

void MceAlternateContext::trace(const char* pFormat, ...)
{
    if (!MceAlternateContext::isDiagnosticsEnabled())
        return;

    va_list args;
    va_start(args, pFormat);
    std::vfprintf(stderr, pFormat, args);
    std::fprintf(stderr, "\n");
    std::fflush(stderr);
    va_end(args);
}

void MceAlternateContext::traceContext(const char* pLabel, MceAlternateContext const* pCtx)
{
    if (!MceAlternateContext::isDiagnosticsEnabled())
        return;
    std::fprintf(stderr, "[MCE-TRACE] %s: this=%p state=%d selMade=%d inSelBranch=%d wrapper=%d nextIdx=%d curIdx=%d\n",
        pLabel, static_cast<void const*>(pCtx),
        static_cast<int>(pCtx->meState),
        pCtx->mbSelectionMade ? 1 : 0,
        pCtx->mbInSelectedBranch ? 1 : 0,
        static_cast<int>(pCtx->meCurrentWrapper),
        static_cast<int>(pCtx->mnNextChoiceIndex),
        static_cast<int>(pCtx->mnCurrentChoiceIndex));
    std::fflush(stderr);
}

void MceAlternateContext::traceNsStack(const char* pLabel, MceAlternateContext const* pCtx)
{
    if (!MceAlternateContext::isDiagnosticsEnabled())
        return;
    std::fprintf(stderr, "[MCE-TRACE] %s: nsStackDepth=%zu\n", pLabel, pCtx->maNamespaceStack.size());
    for (size_t i = 0; i < pCtx->maNamespaceStack.size(); ++i) {
        for (const auto& rPair : pCtx->maNamespaceStack[i]) {
            ::rtl::OString prefix = ::rtl::OUStringToOString(rPair.first, RTL_TEXTENCODING_UTF8);
            ::rtl::OString uri = ::rtl::OUStringToOString(rPair.second, RTL_TEXTENCODING_UTF8);
            std::fprintf(stderr, "  [%zu] prefix='%s' uri='%s'\n",
                i, prefix.getStr(), uri.getStr());
        }
    }
    std::fflush(stderr);
}

} // namespace core
} // namespace oox