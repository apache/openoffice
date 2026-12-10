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



#ifndef OOX_CORE_MCEALTERNATECONTEXT_HXX
#define OOX_CORE_MCEALTERNATECONTEXT_HXX

#include <com/sun/star/xml/sax/XFastContextHandler.hpp>
#include <com/sun/star/xml/sax/XFastAttributeList.hpp>
#include <cppuhelper/implbase1.hxx>
#include <rtl/ustring.hxx>
#include <vector>
#include "oox/core/mceprocessor.hxx"
#include "oox/dllapi.h"

namespace oox {
namespace core {

/** Context handler for mc:AlternateContent elements.

    Implements Phase 1 MCE support: mc:AlternateContent,
    mc:Choice, mc:Fallback selection based on mc:Requires namespace
    resolution, plus mc:Ignorable and mc:ProcessContent processing.

    Unselected branches are discarded (their events are swallowed).
    Unknown namespaces listed in mc:Ignorable are silently skipped
    unless mc:ProcessContent explicitly includes them.
*/
class OOX_DLLPUBLIC MceAlternateContext : public ::cppu::WeakImplHelper1<
    ::com::sun::star::xml::sax::XFastContextHandler >
{
public:
    OOX_DLLPUBLIC MceAlternateContext(
        const ::com::sun::star::uno::Reference<
            ::com::sun::star::xml::sax::XFastContextHandler >& xDelegate );

    virtual OOX_DLLPUBLIC ~MceAlternateContext();

    // com.sun.star.xml.sax.XFastContextHandler interface
    virtual void SAL_CALL startFastElement(
        ::sal_Int32 Element,
        const ::com::sun::star::uno::Reference<
            ::com::sun::star::xml::sax::XFastAttributeList >& Attribs ) override;
    virtual void SAL_CALL startUnknownElement(
        const ::rtl::OUString& Namespace,
        const ::rtl::OUString& Name,
        const ::com::sun::star::uno::Reference<
            ::com::sun::star::xml::sax::XFastAttributeList >& Attribs ) override;
    virtual void SAL_CALL endFastElement( ::sal_Int32 Element ) override;
    virtual void SAL_CALL endUnknownElement(
        const ::rtl::OUString& Namespace,
        const ::rtl::OUString& Name ) override;
    virtual ::com::sun::star::uno::Reference<
        ::com::sun::star::xml::sax::XFastContextHandler > SAL_CALL
        createFastChildContext(
        ::sal_Int32 Element,
        const ::com::sun::star::uno::Reference<
            ::com::sun::star::xml::sax::XFastAttributeList >& Attribs ) override;
    virtual ::com::sun::star::uno::Reference<
        ::com::sun::star::xml::sax::XFastContextHandler > SAL_CALL
        createUnknownChildContext(
        const ::rtl::OUString& Namespace,
        const ::rtl::OUString& Name,
        const ::com::sun::star::uno::Reference<
            ::com::sun::star::xml::sax::XFastAttributeList >& Attribs ) override;
    virtual void SAL_CALL characters( const ::rtl::OUString& aChars ) override;

    /** Pushes namespace declarations from an element's attributes onto
        the namespace stack. Called when entering an element. */
    OOX_DLLPUBLIC void pushNamespaces(
        const ::com::sun::star::uno::Reference<
            ::com::sun::star::xml::sax::XFastAttributeList >& rAttribs );

    /** Pops the top namespace declaration set from the stack. Called when
        leaving an element. */
    void popNamespaces();

    /** Resolves a namespace prefix to a URI using the full namespace stack
        (ancestor declarations are overridden by more local declarations). */
    ::rtl::OUString resolvePrefix(
        const ::rtl::OUString& rPrefix ) const;

    /** Initializes the namespace stack from the creator's namespace state.
        Called by the creator (FragmentHandler, OOXMLFastDocumentHandler, etc.) */
    void initNamespaceStack(
        const std::vector< std::vector< std::pair< ::rtl::OUString, ::rtl::OUString > > >& rNamespaceStack );

    /** Sets the supported namespace set for this import format.
        Called by the creator (FragmentHandler, OOXMLFastDocumentHandler, etc.). */
    void setSupportedNamespaces(
        const std::vector< ::rtl::OUString >& rNamespaces );

    /** Checks whether a namespace URI is supported by the active import path. */
    bool isNamespaceSupported( const ::rtl::OUString& rNamespaceURI ) const;

    /** Sets the namespace token of the markup-compatibility namespace for
        the active parser. Element comparisons are then performed against
        namespace-qualified tokens ((nsToken | localToken)). The default
        (0) keeps legacy bare-local-token behaviour for direct callers. */
    void setMarkupCompatNamespaceToken( ::sal_Int32 nNamespaceToken );

private:
    enum State
    {
        STATE_INITIAL,           ///< Before any Choice/Fallback seen
        STATE_CHOICE_SCAN,       ///< Scanning Choice branches, none selected yet
        STATE_CHOICE_SELECTED,   ///< An eligible Choice was selected
        STATE_FALLBACK_SELECTED, ///< Fallback was selected
        STATE_DONE               ///< AlternateContent ended
    };

    enum WrapperType
    {
        WR_NONE,       ///< Not inside a Choice or Fallback wrapper
        WR_CHOICE,     ///< Inside a Choice element
        WR_FALLBACK    ///< Inside a Fallback element
    };

    ::com::sun::star::uno::Reference<
        ::com::sun::star::xml::sax::XFastContextHandler > mxDelegate;

    State               meState;
    MceProcessor::Selection maSelection;
    sal_Int32           mnNextChoiceIndex;    ///< Index of next Choice to evaluate
    sal_Int32           mnCurrentChoiceIndex; ///< Index of current Choice (0-based), -1 if not in Choice
    WrapperType         meCurrentWrapper;     ///< Current wrapper type (Choice, Fallback, or none)
    bool                mbInFallback;         ///< Currently inside Fallback element (redundant with WR_FALLBACK)
    bool                mbHasFallback;
    bool                mbInSelectedBranch;   ///< Currently inside the selected branch (forwarding to delegate)
    bool                mbSelectionMade;      ///< True once any branch (Choice or Fallback) has been selected

    ::rtl::OUString     maMarkupCompatNamespace;

    /** Namespace token (high 16 bits) of the markup-compatibility
        namespace in the active parser; 0 = bare local tokens expected. */
    ::sal_Int32         mnMarkupCompatNamespaceToken;

    /** True if Element is the given markup-compatibility element, comparing
        against (mnMarkupCompatNamespaceToken | nLocalToken). */
    bool isMceElement( ::sal_Int32 nElement, ::sal_Int32 nLocalToken ) const;

    /** Namespace stack: each element on the stack is a map from prefix
        to namespace URI. The top of the stack represents the current
        in-scope namespace declarations. */
    std::vector< std::vector< std::pair< ::rtl::OUString, ::rtl::OUString > > > maNamespaceStack;

    /** Namespaces declared as ignorable via mc:Ignorable. */
    std::vector< ::rtl::OUString > maIgnorableNamespaces;

    /** Qualified element names (namespace URI + local name) that should be
        processed even when in an ignorable namespace, per mc:ProcessContent. */
    std::vector< std::pair< ::rtl::OUString, ::rtl::OUString > > maProcessContentElements;

    /** Evaluates a mc:Choice element's Requires attribute and updates
        the selection state. */
    void implEvaluateChoice(
        const ::com::sun::star::uno::Reference<
            ::com::sun::star::xml::sax::XFastAttributeList >& rAttribs );

    /** Returns a null context that discards all events. */
    ::com::sun::star::uno::Reference<
        ::com::sun::star::xml::sax::XFastContextHandler > implCreateNullContext();

    /** Checks whether a namespace is in the ignorable list. */
    bool isIgnorableNamespace( const ::rtl::OUString& rNamespaceURI ) const;

    /** Checks whether a qualified element name is listed in mc:ProcessContent
        and should therefore be processed even when in an ignorable namespace. */
    bool isProcessContentElement(
        const ::rtl::OUString& rNamespaceURI,
        const ::rtl::OUString& rLocalName ) const;

    /** Parses a whitespace-separated list of namespace prefixes from an
        attribute value, resolving each to a namespace URI using the current
        namespace stack. */
    std::vector< ::rtl::OUString > resolvePrefixList(
        const ::rtl::OUString& rRequires ) const;

    /** Processes the mc:Ignorable attribute, adding each referenced
        namespace URI to the ignorable namespaces list. */
    void processIgnorableAttribute(
        const ::com::sun::star::uno::Reference<
            ::com::sun::star::xml::sax::XFastAttributeList >& rAttribs );

    /** Processes the mc:ProcessContent attribute, adding each qualified
        element name to the set of elements to process even when in an
        ignorable namespace. */
    void processProcessContent(
        const ::com::sun::star::uno::Reference<
            ::com::sun::star::xml::sax::XFastAttributeList >& rAttribs );

    /** Returns the namespace URI for a fast token, or empty if unknown. */
    ::rtl::OUString getNamespaceForToken( sal_Int32 nToken ) const;

    /** Returns the local name for a fast token, or empty if unknown. */
    ::rtl::OUString getLocalNameForToken( sal_Int32 nToken ) const;

    // Diagnostic tracing support (enabled via MCE_DIAGNOSTICS env var)
    static bool isDiagnosticsEnabled();
    static void trace(const char* pFormat, ...);
    static void traceContext(const char* pLabel, MceAlternateContext const* pCtx);
    static void traceNsStack(const char* pLabel, MceAlternateContext const* pCtx);

public:
    // Public accessor for diagnostics enabled state (used by external handlers)
    static bool isDiagnosticsEnabledPublic();

private:
    std::vector< ::rtl::OUString > maSupportedNamespaces;
};

} // namespace core
} // namespace oox

#endif
