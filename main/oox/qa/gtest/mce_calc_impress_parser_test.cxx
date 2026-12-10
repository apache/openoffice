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

// Parser-level MCE integration tests for the Calc (XLSX) and Impress
// (PPTX) import paths.
//
// XML is fed through the real SAX FastParser, the production oox token
// handler and production fragment handlers:
//  - Calc: oox::xls::ExcelFilter + oox::vml::DrawingFragment (the
//    production handler for legacy/VML drawing parts referenced from
//    worksheets; interception via FragmentHandler2/FragmentHandler).
//    Full worksheet import requires a spreadsheet document model
//    (SFX bootstrap), unavailable in this gtest context; the VML
//    drawing part is the production Calc path exercised here.
//  - Impress: oox::ppt::PowerPointImport + oox::ppt::SlideFragmentHandler
//    (production slide import; interception via FragmentHandler
//    forwarding and the shape-context ContextHandler hook).
//
// Assertions check both the selected branch's shapes (by id/name) and
// the absence of rejected branches' shapes.

#include "gtest/gtest.h"

#include <map>
#include <set>
#include <string>
#include <vector>

#include <com/sun/star/uno/XComponentContext.hpp>
#include <com/sun/star/lang/XMultiComponentFactory.hpp>
#include <com/sun/star/lang/XSingleComponentFactory.hpp>
#include <com/sun/star/xml/sax/XFastParser.hpp>
#include <com/sun/star/xml/sax/XFastDocumentHandler.hpp>
#include <com/sun/star/xml/sax/XFastTokenHandler.hpp>
#include <com/sun/star/xml/sax/InputSource.hpp>
#include <com/sun/star/io/XInputStream.hpp>
#include <comphelper/seqstream.hxx>
#include <cppuhelper/component_context.hxx>
#include <cppuhelper/implbase2.hxx>
#include <com/sun/star/lang/XMultiServiceFactory.hpp>
#include <cppuhelper/shlib.hxx>
#include <rtl/ustring.hxx>

#include <com/sun/star/frame/XModel.hpp>
#include <com/sun/star/frame/XController.hpp>
#include <com/sun/star/lang/XMultiServiceFactory.hpp>
#include <com/sun/star/beans/PropertyValue.hpp>
#include <oox/core/fasttokenhandler.hxx>
#include <oox/token/namespaces.hxx>

#include <oox/xls/excelfilter.hxx>
#include <oox/vml/vmldrawing.hxx>
#include <oox/vml/vmldrawingfragment.hxx>
#include <oox/vml/vmlshapecontainer.hxx>
#include <oox/vml/vmlshape.hxx>

#include <oox/ppt/pptimport.hxx>
#include <oox/ppt/slidefragmenthandler.hxx>
#include <oox/ppt/slidepersist.hxx>
#include <oox/ppt/pptshape.hxx>
#include <oox/drawingml/shape.hxx>
#include <oox/drawingml/textbody.hxx>
#include <oox/drawingml/textparagraph.hxx>
#include <oox/drawingml/textrun.hxx>

using namespace ::com::sun::star;

// Set by mce_main.cxx (bootstrap context with types registry loaded).
extern ::com::sun::star::uno::Reference< ::com::sun::star::uno::XComponentContext > g_mceTestContext;

namespace {

// Delegating service manager: the bare bootstrap context has no services
// registry, so com.sun.star.xml.sax.FastParser (needed by XmlFilterBase
// construction) is provided directly from fastsax.uno.so; everything
// else delegates to the bootstrap service manager.
class DelegatingFactory : public ::cppu::WeakImplHelper2< lang::XMultiComponentFactory, lang::XMultiServiceFactory >
{
public:
    explicit DelegatingFactory(
        const uno::Reference< lang::XMultiComponentFactory >& rxDelegate ) :
        mxDelegate( rxDelegate ) {}

    uno::Reference< uno::XInterface > SAL_CALL createInstanceWithContext(
        const ::rtl::OUString& rServiceSpecifier,
        const uno::Reference< uno::XComponentContext >& rxContext )
    {
        uno::Reference< lang::XSingleComponentFactory > xFactory =
            getServiceFactory( rServiceSpecifier );
        if ( xFactory.is() )
            return xFactory->createInstanceWithContext( rxContext );
        return mxDelegate->createInstanceWithContext( rServiceSpecifier, rxContext );
    }

    uno::Reference< uno::XInterface > SAL_CALL createInstanceWithArgumentsAndContext(
        const ::rtl::OUString& rServiceSpecifier,
        const uno::Sequence< uno::Any >& rArguments,
        const uno::Reference< uno::XComponentContext >& rxContext )
    {
        return mxDelegate->createInstanceWithArgumentsAndContext(
            rServiceSpecifier, rArguments, rxContext );
    }

    uno::Sequence< ::rtl::OUString > SAL_CALL getAvailableServiceNames()
    {
        return mxDelegate->getAvailableServiceNames();
    }

    // XMultiServiceFactory (queried by FilterBase/XmlFilterBase)
    uno::Reference< uno::XInterface > SAL_CALL createInstance(
        const ::rtl::OUString& rServiceSpecifier )
    {
        uno::Reference< lang::XSingleComponentFactory > xFactory =
            getServiceFactory( rServiceSpecifier );
        if ( xFactory.is() )
            return xFactory->createInstanceWithContext(
                uno::Reference< uno::XComponentContext >( g_mceTestContext ) );
        uno::Reference< lang::XMultiServiceFactory > xMSF( mxDelegate, uno::UNO_QUERY );
        return xMSF.is() ? xMSF->createInstance( rServiceSpecifier )
                         : uno::Reference< uno::XInterface >();
    }

    uno::Reference< uno::XInterface > SAL_CALL createInstanceWithArguments(
        const ::rtl::OUString& rServiceSpecifier,
        const uno::Sequence< uno::Any >& rArguments )
    {
        uno::Reference< lang::XMultiServiceFactory > xMSF( mxDelegate, uno::UNO_QUERY );
        return xMSF.is() ? xMSF->createInstanceWithArguments( rServiceSpecifier, rArguments )
                         : uno::Reference< uno::XInterface >();
    }

private:
    uno::Reference< lang::XSingleComponentFactory > getFactory(
        const char* pLib, const char* pImpl )
    {
        std::map< std::string, uno::Reference< lang::XSingleComponentFactory > >::iterator aIt =
            maFactories.find( pImpl );
        if ( aIt != maFactories.end() )
            return aIt->second;

        uno::Reference< lang::XMultiServiceFactory > xMSF( mxDelegate, uno::UNO_QUERY );
        uno::Reference< uno::XInterface > xFactory = ::cppu::loadSharedLibComponentFactory(
            ::rtl::OUString::createFromAscii( pLib ),
            ::rtl::OUString(),
            ::rtl::OUString::createFromAscii( pImpl ),
            xMSF,
            uno::Reference< registry::XRegistryKey >() );
        uno::Reference< lang::XSingleComponentFactory > xResult( xFactory, uno::UNO_QUERY );
        maFactories[ pImpl ] = xResult;
        return xResult;
    }

    uno::Reference< lang::XSingleComponentFactory > getFastParserFactory()
    {
        return getFactory( "fastsax.uno",
            "com.sun.star.comp.extensions.xml.sax.FastParser" );
    }

    // Returns a shlib-loaded entry for known services, or null.
    uno::Reference< lang::XSingleComponentFactory > getServiceFactory(
        const ::rtl::OUString& rServiceSpecifier )
    {
        if ( rServiceSpecifier.equalsAsciiL(
            RTL_CONSTASCII_STRINGPARAM( "com.sun.star.xml.sax.FastParser" ) ) )
            return getFastParserFactory();
        else if ( rServiceSpecifier.equalsAsciiL(
            RTL_CONSTASCII_STRINGPARAM( "com.sun.star.embed.StorageFactory" ) ) )
            return getFactory( "xstor", "com.sun.star.comp.embed.StorageFactory" );
        else if ( rServiceSpecifier.equalsAsciiL(
            RTL_CONSTASCII_STRINGPARAM( "com.sun.star.comp.packages.zip.ZipFileAccess" ) ) )
            return getFactory( "package2", "com.sun.star.comp.package.zip.ZipFileAccess" );
        else if ( rServiceSpecifier.equalsAsciiL(
            RTL_CONSTASCII_STRINGPARAM( "com.sun.star.packages.Package" ) ) )
            return getFactory( "package2", "com.sun.star.packages.comp.ZipPackage" );
        else if ( rServiceSpecifier.equalsAsciiL(
            RTL_CONSTASCII_STRINGPARAM( "com.sun.star.packages.manifest.ManifestReader" ) ) )
            return getFactory( "package2", "com.sun.star.packages.manifest.comp.ManifestReader" );
        else if ( rServiceSpecifier.equalsAsciiL(
            RTL_CONSTASCII_STRINGPARAM( "com.sun.star.packages.manifest.ManifestWriter" ) ) )
            return getFactory( "package2", "com.sun.star.packages.manifest.comp.ManifestWriter" );
        return uno::Reference< lang::XSingleComponentFactory >();
    }

    uno::Reference< lang::XMultiComponentFactory > mxDelegate;
    std::map< std::string, uno::Reference< lang::XSingleComponentFactory > > maFactories;
};

uno::Reference< uno::XComponentContext > makeTestContext()
{
    uno::Reference< uno::XComponentContext > xBase = g_mceTestContext;
    uno::Reference< lang::XMultiComponentFactory > xFactory(
        new DelegatingFactory(
            uno::Reference< lang::XMultiComponentFactory >(
                xBase->getServiceManager(), uno::UNO_QUERY_THROW ) ) );
    ::cppu::ContextEntry_Init aEntry(
        ::rtl::OUString( RTL_CONSTASCII_USTRINGPARAM(
            "/singletons/com.sun.star.lang.theServiceManager" ) ),
        uno::makeAny( xFactory ) );
    uno::Reference< uno::XComponentContext > xCtx = ::cppu::createComponentContext( &aEntry, 1, xBase );
    return xCtx;
}

// Registers the same namespaces XmlFilterBaseImpl registers in production.
void registerNamespaces( const uno::Reference< xml::sax::XFastParser >& rxParser )
{
    using namespace ::oox;

    struct NsEntry { const sal_Int32 mnToken; const char* mpUrl; };
    static const NsEntry aEntries[] =
    {
        { NMSP_xml,           "http://www.w3.org/XML/1998/namespace" },
        { NMSP_packageRel,    "http://schemas.openxmlformats.org/package/2006/relationships" },
        { NMSP_officeRel,     "http://schemas.openxmlformats.org/officeDocument/2006/relationships" },
        { NMSP_dml,           "http://schemas.openxmlformats.org/drawingml/2006/main" },
        { NMSP_dmlDiagram,    "http://schemas.openxmlformats.org/drawingml/2006/diagram" },
        { NMSP_dmlChart,      "http://schemas.openxmlformats.org/drawingml/2006/chart" },
        { NMSP_dmlChartDr,    "http://schemas.openxmlformats.org/drawingml/2006/chartDrawing" },
        { NMSP_dmlSpreadDr,   "http://schemas.openxmlformats.org/drawingml/2006/spreadsheetDrawing" },
        { NMSP_vml,           "urn:schemas-microsoft-com:vml" },
        { NMSP_vmlOffice,     "urn:schemas-microsoft-com:office:office" },
        { NMSP_vmlWord,       "urn:schemas-microsoft-com:office:word" },
        { NMSP_vmlExcel,      "urn:schemas-microsoft-com:office:excel" },
        { NMSP_vmlPowerpoint, "urn:schemas-microsoft-com:office:powerpoint" },
        { NMSP_xls,           "http://schemas.openxmlformats.org/spreadsheetml/2006/main" },
        { NMSP_ppt,           "http://schemas.openxmlformats.org/presentationml/2006/main" },
        { NMSP_ax,            "http://schemas.microsoft.com/office/2006/activeX" },
        { NMSP_xm,            "http://schemas.microsoft.com/office/excel/2006/main" },
        { NMSP_markupCompat,  "http://schemas.openxmlformats.org/markup-compatibility/2006" }
    };

    for ( size_t i = 0; i < sizeof( aEntries ) / sizeof( aEntries[0] ); ++i )
    {
        rxParser->registerNamespace(
            ::rtl::OUString::createFromAscii( aEntries[i].mpUrl ), aEntries[i].mnToken );
    }
}

void parseXml( const uno::Reference< uno::XComponentContext >& rxContext,
               const uno::Reference< xml::sax::XFastDocumentHandler >& rxHandler,
               const std::string& rXml )
{
    uno::Reference< lang::XMultiComponentFactory > xSMgr(
        rxContext->getServiceManager(), uno::UNO_QUERY_THROW );
    uno::Reference< xml::sax::XFastParser > xParser(
        xSMgr->createInstanceWithContext(
            ::rtl::OUString( RTL_CONSTASCII_USTRINGPARAM(
                "com.sun.star.xml.sax.FastParser" ) ),
            rxContext ),
        uno::UNO_QUERY_THROW );

    registerNamespaces( xParser );
    xParser->setFastDocumentHandler( rxHandler );
    xParser->setTokenHandler(
        uno::Reference< xml::sax::XFastTokenHandler >( new ::oox::core::FastTokenHandler() ) );

    uno::Sequence< sal_Int8 > aBytes( static_cast< sal_Int32 >( rXml.size() ) );
    for ( size_t i = 0; i < rXml.size(); ++i )
        aBytes[i] = static_cast< sal_Int8 >( rXml[i] );

    xml::sax::InputSource aSource;
    aSource.aInputStream.set( new comphelper::SequenceInputStream( aBytes ) );
    xParser->parseStream( aSource );
}

std::string alternateContent( const std::string& rInner )
{
    return "<mc:AlternateContent>" + rInner + "</mc:AlternateContent>";
}

std::string choice( const char* pRequires, const std::string& rInner,
                    const std::string& rExtraAttrs = std::string() )
{
    return std::string( "<mc:Choice Requires=\"" ) + pRequires + "\"" +
        rExtraAttrs + ">" + rInner + "</mc:Choice>";
}

std::string fallback( const std::string& rInner )
{
    return "<mc:Fallback>" + rInner + "</mc:Fallback>";
}

// ---------------------------------------------------------------- Calc

const char* const kVmlNs = "urn:schemas-microsoft-com:vml";
const char* const kMcNs = "http://schemas.openxmlformats.org/markup-compatibility/2006";

std::string vmlShape( const char* pId )
{
    return std::string( "<v:shape id=\"" ) + pId +
        "\" type=\"#_x0000_t75\" style=\"position:absolute;left:0;top:0;width:100pt;height:20pt\"/>";
}

bool hasVmlShape( oox::vml::Drawing& rDrawing, const char* pId )
{
    return rDrawing.getShapes().getShapeById(
        ::rtl::OUString::createFromAscii( pId ), true ) != NULL;
}

// Parses XML through the production Calc VML drawing fragment handler
// (ExcelFilter + vml::DrawingFragment) and returns the drawing.
std::string calcDocument( const std::string& rRootAttrs, const std::string& rInner )
{
    return std::string(
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<xml xmlns:v=\"") + kVmlNs + "\" xmlns:o=\"urn:schemas-microsoft-com:office:office\""
        " xmlns:mc=\"" + kMcNs + "\"" + rRootAttrs + ">" + rInner + "</xml>";
}

// Minimal XModel/XMultiServiceFactory stub. Production fragment
// handlers call XmlFilterBase::importRelations() in their constructors,
// which dereferences the filter storage; the storage is only created by
// FilterBase::filter(). Priming the filter through filter() with an
// empty input stream creates the (empty) storage so handler
// construction is safe; the subsequent importDocument() failure (no
// real document model) is expected and ignored.
class MockModel : public ::cppu::WeakImplHelper2< frame::XModel, lang::XMultiServiceFactory >
{
public:
    // XComponent
    virtual void SAL_CALL dispose() throw() {}
    virtual void SAL_CALL addEventListener(
        const uno::Reference< lang::XEventListener >& ) throw() {}
    virtual void SAL_CALL removeEventListener(
        const uno::Reference< lang::XEventListener >& ) throw() {}
    // XModel
    virtual sal_Bool SAL_CALL attachResource( const ::rtl::OUString&,
        const uno::Sequence< beans::PropertyValue >& ) { return sal_True; }
    virtual ::rtl::OUString SAL_CALL getURL() { return ::rtl::OUString(); }
    virtual uno::Sequence< beans::PropertyValue > SAL_CALL getArgs()
    { return uno::Sequence< beans::PropertyValue >(); }
    virtual void SAL_CALL connectController(
        const uno::Reference< frame::XController >& ) {}
    virtual void SAL_CALL disconnectController(
        const uno::Reference< frame::XController >& ) {}
    virtual void SAL_CALL lockControllers() {}
    virtual void SAL_CALL unlockControllers() {}
    virtual sal_Bool SAL_CALL hasControllersLocked() { return sal_False; }
    virtual uno::Reference< frame::XController > SAL_CALL getCurrentController()
    { return uno::Reference< frame::XController >(); }
    virtual void SAL_CALL setCurrentController(
        const uno::Reference< frame::XController >& ) {}
    virtual uno::Reference< uno::XInterface > SAL_CALL getCurrentSelection()
    { return uno::Reference< uno::XInterface >(); }
    // XMultiServiceFactory
    virtual uno::Reference< uno::XInterface > SAL_CALL createInstance(
        const ::rtl::OUString& )
    { return uno::Reference< uno::XInterface >(); }
    virtual uno::Reference< uno::XInterface > SAL_CALL createInstanceWithArguments(
        const ::rtl::OUString&, const uno::Sequence< uno::Any >& )
    { return uno::Reference< uno::XInterface >(); }
    virtual uno::Sequence< ::rtl::OUString > SAL_CALL getAvailableServiceNames()
    { return uno::Sequence< ::rtl::OUString >(); }
};

uno::Reference< io::XInputStream > makeZipStream()
{
    // Minimal stored-entry ZIP archive (single dummy entry), built
    // byte-wise so ZipStorage creation succeeds during filter priming.
    static const sal_uInt32 aCrcTable[16] = {
        0x00000000, 0x77073096, 0xEE0E612C, 0x990951BA, 0x076DC419, 0x706AF48F, 0xE963A535, 0x9E6495A3,
        0x0EDB8832, 0x79DCB8A4, 0xE0D5E91E, 0x97D2D988, 0x09B64C2B, 0x7EB17CBD, 0xE7B82D07, 0x90BF1D91 };
    const char* pData = "x";
    sal_uInt32 nCrc = 0xFFFFFFFF;
    for ( int i = 0; pData[i]; ++i )
    {
        unsigned char c = static_cast< unsigned char >( pData[i] );
        nCrc = aCrcTable[(nCrc ^ c) & 0x0F] ^ (nCrc >> 4);
        nCrc = aCrcTable[(nCrc ^ (c >> 4)) & 0x0F] ^ (nCrc >> 4);
    }
    nCrc ^= 0xFFFFFFFF;

    std::vector< sal_Int8 > aBytes;
    struct Helpers
    {
        static void put16( std::vector< sal_Int8 >& rBytes, sal_uInt32 nVal )
        {
            rBytes.push_back( static_cast< sal_Int8 >( nVal & 0xFF ) );
            rBytes.push_back( static_cast< sal_Int8 >( (nVal >> 8) & 0xFF ) );
        }
        static void put32( std::vector< sal_Int8 >& rBytes, sal_uInt32 nVal )
        {
            put16( rBytes, nVal & 0xFFFF );
            put16( rBytes, (nVal >> 16) & 0xFFFF );
        }
    };

    const char* pName = "dummy";
    const sal_uInt32 nNameLen = 5;
    const sal_uInt32 nDataLen = 1;

    // Local file header
    Helpers::put32( aBytes, 0x04034B50 );           // PK\x03\x04
    Helpers::put16( aBytes, 20 );                   // version needed
    Helpers::put16( aBytes, 0 );                    // flags
    Helpers::put16( aBytes, 0 );                    // method: stored
    Helpers::put16( aBytes, 0 );                    // time
    Helpers::put16( aBytes, 0 );                    // date
    Helpers::put32( aBytes, nCrc );
    Helpers::put32( aBytes, nDataLen );             // compressed size
    Helpers::put32( aBytes, nDataLen );             // uncompressed size
    Helpers::put16( aBytes, nNameLen );
    Helpers::put16( aBytes, 0 );                    // extra length
    for ( sal_uInt32 i = 0; i < nNameLen; ++i )
        aBytes.push_back( static_cast< sal_Int8 >( pName[i] ) );
    aBytes.push_back( static_cast< sal_Int8 >( pData[0] ) );

    sal_uInt32 nCentralOffset = static_cast< sal_uInt32 >( aBytes.size() );
    // Central directory
    Helpers::put32( aBytes, 0x02014B50 );           // PK\x01\x02
    Helpers::put16( aBytes, 20 );                   // version made by
    Helpers::put16( aBytes, 20 );                   // version needed
    Helpers::put16( aBytes, 0 );                    // flags
    Helpers::put16( aBytes, 0 );                    // method
    Helpers::put16( aBytes, 0 );                    // time
    Helpers::put16( aBytes, 0 );                    // date
    Helpers::put32( aBytes, nCrc );
    Helpers::put32( aBytes, nDataLen );
    Helpers::put32( aBytes, nDataLen );
    Helpers::put16( aBytes, nNameLen );
    Helpers::put16( aBytes, 0 );                    // extra
    Helpers::put16( aBytes, 0 );                    // comment
    Helpers::put16( aBytes, 0 );                    // disk
    Helpers::put16( aBytes, 0 );                    // internal attrs
    Helpers::put32( aBytes, 0 );                    // external attrs
    Helpers::put32( aBytes, 0 );                    // local header offset
    for ( sal_uInt32 i = 0; i < nNameLen; ++i )
        aBytes.push_back( static_cast< sal_Int8 >( pName[i] ) );
    sal_uInt32 nCentralSize = static_cast< sal_uInt32 >( aBytes.size() ) - nCentralOffset;

    // End of central directory
    Helpers::put32( aBytes, 0x06054B50 );           // PK\x05\x06
    Helpers::put16( aBytes, 0 );
    Helpers::put16( aBytes, 0 );
    Helpers::put16( aBytes, 1 );                    // entries on disk
    Helpers::put16( aBytes, 1 );                    // total entries
    Helpers::put32( aBytes, nCentralSize );
    Helpers::put32( aBytes, nCentralOffset );
    Helpers::put16( aBytes, 0 );                    // comment length

    uno::Sequence< sal_Int8 > aSeq( static_cast< sal_Int32 >( aBytes.size() ) );
    for ( size_t i = 0; i < aBytes.size(); ++i )
        aSeq[i] = aBytes[i];
    return uno::Reference< io::XInputStream >( new comphelper::SequenceInputStream( aSeq ) );
}

void primeFilterStorage( ::oox::core::XmlFilterBase& rFilter )
{
    uno::Reference< frame::XModel > xModel( new MockModel() );
    rFilter.setTargetDocument(
        uno::Reference< lang::XComponent >( xModel, uno::UNO_QUERY ) );

    uno::Sequence< beans::PropertyValue > aMediaDesc( 2 );
    aMediaDesc[0].Name = ::rtl::OUString( RTL_CONSTASCII_USTRINGPARAM( "InputStream" ) );
    aMediaDesc[0].Value = uno::makeAny( makeZipStream() );
    aMediaDesc[1].Name = ::rtl::OUString( RTL_CONSTASCII_USTRINGPARAM( "Overwrite" ) );
    aMediaDesc[1].Value = uno::makeAny( sal_True );

    try
    {
        // Creates the filter storage; importDocument() itself is
        // expected to fail without a real document model.
        rFilter.filter( aMediaDesc );
    }
    catch ( ... )
    {
    }
}

class CalcRun
{
public:
    CalcRun() :
        mxContext( makeTestContext() ),
        mxFilter( new ::oox::xls::ExcelFilter( mxContext ) ),
        mxDrawing( new ::oox::vml::Drawing(
            *mxFilter, uno::Reference< drawing::XDrawPage >(),
            ::oox::vml::VMLDRAWING_EXCEL ) )
    {
        primeFilterStorage( *mxFilter );
    }

    void parse( const std::string& rXml )
    {
        ::rtl::Reference< ::oox::vml::DrawingFragment > xHandler(
            new ::oox::vml::DrawingFragment( *mxFilter,
                ::rtl::OUString( RTL_CONSTASCII_USTRINGPARAM( "test.vml" ) ), *mxDrawing ) );
        parseXml( mxContext,
            uno::Reference< xml::sax::XFastDocumentHandler >( xHandler.get() ), rXml );
    }

    bool hasShape( const char* pId ) const { return hasVmlShape( *mxDrawing, pId ); }

private:
    uno::Reference< uno::XComponentContext > mxContext;
    ::rtl::Reference< ::oox::xls::ExcelFilter > mxFilter;
    boost::shared_ptr< ::oox::vml::Drawing > mxDrawing;
};

// ---------------------------------------------------------------- Impress

const char* const kPptNs = "http://schemas.openxmlformats.org/presentationml/2006/main";
const char* const kDmlNs = "http://schemas.openxmlformats.org/drawingml/2006/main";

std::string pptShape( const char* pName )
{
    return std::string( "<p:sp><p:nvSpPr><p:cNvPr id=\"2\" name=\"" ) + pName +
        "\"/><p:cNvSpPr/></p:nvSpPr><p:spPr/></p:sp>";
}

void collectShapeNames( const ::oox::drawingml::ShapePtr& rxShape,
                        std::set< std::string >& rNames )
{
    if ( !rxShape.get() )
        return;
    rNames.insert( ::rtl::OUStringToOString( rxShape->getName(), RTL_TEXTENCODING_UTF8 ).getStr() );
    const std::vector< ::oox::drawingml::ShapePtr >& rChildren = rxShape->getChildren();
    for ( size_t i = 0; i < rChildren.size(); ++i )
        collectShapeNames( rChildren[i], rNames );
}

std::string impressDocument( const std::string& rRootAttrs, const std::string& rInner )
{
    return std::string(
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<p:sld xmlns:p=\"") + kPptNs + "\" xmlns:a=\"" + kDmlNs +
        "\" xmlns:mc=\"" + kMcNs + "\"" + rRootAttrs +
        "><p:cSld><p:spTree>" + rInner + "</p:spTree></p:cSld></p:sld>";
}

class ImpressRun
{
public:
    ImpressRun() :
        mxContext( makeTestContext() ),
        mxFilter( new ::oox::ppt::PowerPointImport( mxContext ) ),
        mxShapes( new ::oox::ppt::PPTShape(
            ::oox::ppt::Slide, "com.sun.star.drawing.GroupShape" ) ),
        mxPersist( new ::oox::ppt::SlidePersist( *mxFilter, sal_False, sal_False,
            uno::Reference< drawing::XDrawPage >(), mxShapes,
            ::oox::drawingml::TextListStylePtr() ) )
    {
        primeFilterStorage( *mxFilter );
    }

    void parse( const std::string& rXml )
    {
        ::rtl::Reference< ::oox::ppt::SlideFragmentHandler > xHandler(
            new ::oox::ppt::SlideFragmentHandler( *mxFilter,
                ::rtl::OUString( RTL_CONSTASCII_USTRINGPARAM( "test.xml" ) ),
                mxPersist, ::oox::ppt::Slide ) );
        parseXml( mxContext,
            uno::Reference< xml::sax::XFastDocumentHandler >( xHandler.get() ), rXml );
    }

    std::set< std::string > shapeNames() const
    {
        std::set< std::string > aNames;
        collectShapeNames( mxPersist->getShapes(), aNames );
        return aNames;
    }

    bool hasShape( const char* pName ) const
    {
        return shapeNames().count( pName ) != 0;
    }

    bool hasShapeText( const char* pNeedle ) const
    {
        std::vector< ::oox::drawingml::ShapePtr > aStack;
        aStack.push_back( mxPersist->getShapes() );
        while ( !aStack.empty() )
        {
            ::oox::drawingml::ShapePtr xShape = aStack.back();
            aStack.pop_back();
            if ( !xShape.get() )
                continue;
            aStack.insert( aStack.end(), xShape->getChildren().begin(),
                           xShape->getChildren().end() );
            ::oox::drawingml::TextBodyPtr xBody = xShape->getTextBody();
            if ( !xBody.get() )
                continue;
            const ::oox::drawingml::TextParagraphVector& rParas = xBody->getParagraphs();
            for ( size_t i = 0; i < rParas.size(); ++i )
            {
                const ::oox::drawingml::TextParagraph& rPara = *rParas[i];
                for ( size_t j = 0; j < rPara.getRuns().size(); ++j )
                {
                    std::string sText = ::rtl::OUStringToOString(
                        rPara.getRuns()[j]->getText(), RTL_TEXTENCODING_UTF8 ).getStr();
                    if ( sText.find( pNeedle ) != std::string::npos )
                        return true;
                }
            }
        }
        return false;
    }

private:
    uno::Reference< uno::XComponentContext > mxContext;
    ::rtl::Reference< ::oox::ppt::PowerPointImport > mxFilter;
    ::oox::drawingml::ShapePtr mxShapes;
    ::oox::ppt::SlidePersistPtr mxPersist;
};

} // anonymous namespace

// ================================================================ Calc

TEST(MceCalcParserTest, EligibleChoiceSuppressesFallback)
{
    CalcRun aRun;
    aRun.parse( calcDocument( "",
        alternateContent(
            choice( "v", vmlShape( "eligible1" ) ) +
            fallback( vmlShape( "fallback1" ) ) ) ) );

    EXPECT_TRUE( aRun.hasShape( "eligible1" ) ) << "eligible Choice shape missing";
    EXPECT_FALSE( aRun.hasShape( "fallback1" ) ) << "Fallback shape leaked";
}

TEST(MceCalcParserTest, NoEligibleChoiceSelectsFallback)
{
    CalcRun aRun;
    aRun.parse( calcDocument( "",
        alternateContent(
            choice( "x14", vmlShape( "ineligible1" ) ) +
            fallback( vmlShape( "fallbacksel1" ) ) ) ) );

    EXPECT_TRUE( aRun.hasShape( "fallbacksel1" ) ) << "Fallback shape missing";
    EXPECT_FALSE( aRun.hasShape( "ineligible1" ) ) << "ineligible Choice shape leaked";
}

TEST(MceCalcParserTest, NestedAlternateContent)
{
    std::string sNested = alternateContent(
        choice( "v", vmlShape( "nestedinner1" ) ) +
        fallback( vmlShape( "nestedfb1" ) ) );

    CalcRun aRun;
    aRun.parse( calcDocument( "",
        alternateContent(
            choice( "v", vmlShape( "outer1" ) + sNested ) +
            fallback( vmlShape( "outerfb1" ) ) ) ) );

    EXPECT_TRUE( aRun.hasShape( "outer1" ) ) << "outer Choice shape missing";
    EXPECT_TRUE( aRun.hasShape( "nestedinner1" ) ) << "nested eligible shape missing";
    EXPECT_FALSE( aRun.hasShape( "nestedfb1" ) ) << "nested Fallback leaked";
    EXPECT_FALSE( aRun.hasShape( "outerfb1" ) ) << "outer Fallback leaked";
}

TEST(MceCalcParserTest, AlternateContentInDrawingPart)
{
    // AlternateContent directly under the drawing part root, as produced
    // for legacy drawings referenced from a worksheet.
    CalcRun aRun;
    aRun.parse( calcDocument( "",
        alternateContent(
            choice( "v", vmlShape( "drawingeligible1" ) ) +
            fallback( vmlShape( "drawingfb1" ) ) ) ) );

    EXPECT_TRUE( aRun.hasShape( "drawingeligible1" ) ) << "drawing eligible shape missing";
    EXPECT_FALSE( aRun.hasShape( "drawingfb1" ) ) << "drawing Fallback leaked";
}

TEST(MceCalcParserTest, InheritedNamespaceDeclaration)
{
    // xmlns:v is declared on the root <xml> element (ancestor); the
    // Requires prefix must resolve through the inherited declaration.
    CalcRun aRun;
    aRun.parse( calcDocument( " mc:Ignorable=\"v\"",
        alternateContent(
            choice( "v", vmlShape( "inherited1" ) ) +
            fallback( vmlShape( "inheritedfb1" ) ) ) ) );

    EXPECT_TRUE( aRun.hasShape( "inherited1" ) ) << "inherited-namespace shape missing";
    EXPECT_FALSE( aRun.hasShape( "inheritedfb1" ) ) << "Fallback leaked";
}

TEST(MceCalcParserTest, OrdinaryContentAfterAlternateContent)
{
    CalcRun aRun;
    aRun.parse( calcDocument( "",
        alternateContent(
            choice( "v", vmlShape( "eligible2" ) ) +
            fallback( vmlShape( "fallback2" ) ) ) +
        vmlShape( "after1" ) ) );

    EXPECT_TRUE( aRun.hasShape( "eligible2" ) ) << "eligible shape missing";
    EXPECT_FALSE( aRun.hasShape( "fallback2" ) ) << "Fallback leaked";
    EXPECT_TRUE( aRun.hasShape( "after1" ) ) << "trailing ordinary shape missing";
}

// ================================================================ Impress

TEST(MceImpressParserTest, EligibleChoiceSuppressesFallback)
{
    ImpressRun aRun;
    aRun.parse( impressDocument( "",
        alternateContent(
            choice( "p", pptShape( "ELIGIBLE_SHAPE" ) ) +
            fallback( pptShape( "FALLBACK_SHAPE" ) ) ) ) );

    EXPECT_TRUE( aRun.hasShape( "ELIGIBLE_SHAPE" ) ) << "eligible Choice shape missing";
    EXPECT_FALSE( aRun.hasShape( "FALLBACK_SHAPE" ) ) << "Fallback shape leaked";
}

TEST(MceImpressParserTest, NoEligibleChoiceSelectsFallback)
{
    ImpressRun aRun;
    aRun.parse( impressDocument( "",
        alternateContent(
            choice( "x14", pptShape( "INELIGIBLE_SHAPE" ) ) +
            fallback( pptShape( "FALLBACK_SELECTED_SHAPE" ) ) ) ) );

    EXPECT_TRUE( aRun.hasShape( "FALLBACK_SELECTED_SHAPE" ) ) << "Fallback shape missing";
    EXPECT_FALSE( aRun.hasShape( "INELIGIBLE_SHAPE" ) ) << "ineligible Choice leaked";
}

TEST(MceImpressParserTest, NestedAlternateContent)
{
    std::string sNested = alternateContent(
        choice( "p", pptShape( "NESTED_INNER_SHAPE" ) ) +
        fallback( pptShape( "NESTED_FALLBACK_SHAPE" ) ) );
    std::string sInner = pptShape( "OUTER_SHAPE" ) + sNested;

    ImpressRun aRun;
    aRun.parse( impressDocument( "",
        alternateContent(
            choice( "p", sInner ) +
            fallback( pptShape( "OUTER_FALLBACK_SHAPE" ) ) ) ) );

    EXPECT_TRUE( aRun.hasShape( "OUTER_SHAPE" ) ) << "outer Choice shape missing";
    EXPECT_TRUE( aRun.hasShape( "NESTED_INNER_SHAPE" ) ) << "nested eligible shape missing";
    EXPECT_FALSE( aRun.hasShape( "NESTED_FALLBACK_SHAPE" ) ) << "nested Fallback leaked";
    EXPECT_FALSE( aRun.hasShape( "OUTER_FALLBACK_SHAPE" ) ) << "outer Fallback leaked";
}

TEST(MceImpressParserTest, AlternateContentInSlideContext)
{
    // AlternateContent in the slide shape tree (spTree), wrapping a shape.
    ImpressRun aRun;
    aRun.parse( impressDocument( " mc:Ignorable=\"p14\"",
        alternateContent(
            choice( "p", pptShape( "SLIDE_ELIGIBLE_SHAPE" ) ) +
            fallback( pptShape( "SLIDE_FALLBACK_SHAPE" ) ) ) ) );

    EXPECT_TRUE( aRun.hasShape( "SLIDE_ELIGIBLE_SHAPE" ) ) << "slide eligible shape missing";
    EXPECT_FALSE( aRun.hasShape( "SLIDE_FALLBACK_SHAPE" ) ) << "slide Fallback leaked";
}

TEST(MceImpressParserTest, InheritedNamespaceDeclaration)
{
    // xmlns:p declared on the root <p:sld> element; Requires="p" must
    // resolve through the inherited declaration from spTree depth.
    ImpressRun aRun;
    aRun.parse( impressDocument( "",
        alternateContent(
            choice( "p", pptShape( "INHERITED_ELIGIBLE_SHAPE" ) ) +
            fallback( pptShape( "INHERITED_FALLBACK_SHAPE" ) ) ) ) );

    EXPECT_TRUE( aRun.hasShape( "INHERITED_ELIGIBLE_SHAPE" ) ) << "inherited-namespace shape missing";
    EXPECT_FALSE( aRun.hasShape( "INHERITED_FALLBACK_SHAPE" ) ) << "Fallback leaked";
}

TEST(MceImpressParserTest, OrdinaryContentAfterAlternateContent)
{
    ImpressRun aRun;
    aRun.parse( impressDocument( "",
        alternateContent(
            choice( "p", pptShape( "ELIGIBLE2_SHAPE" ) ) +
            fallback( pptShape( "FALLBACK2_SHAPE" ) ) ) +
        pptShape( "AFTER_SHAPE" ) ) );

    EXPECT_TRUE( aRun.hasShape( "ELIGIBLE2_SHAPE" ) ) << "eligible shape missing";
    EXPECT_FALSE( aRun.hasShape( "FALLBACK2_SHAPE" ) ) << "Fallback leaked";
    EXPECT_TRUE( aRun.hasShape( "AFTER_SHAPE" ) ) << "trailing ordinary shape missing";
}

// AlternateContent inside a shape's text body (TextBodyContext parent,
// which previously dropped both branches: no interception and a null
// default return).
TEST(MceImpressParserTest, AlternateContentInTextBody)
{
    std::string sShape = std::string(
        "<p:sp><p:nvSpPr><p:cNvPr id=\"2\" name=\"TXBODY_SHAPE\"/><p:cNvSpPr/></p:nvSpPr>"
        "<p:spPr/><p:txBody><a:bodyPr/>") +
        alternateContent(
            choice( "a", "<a:p><a:r><a:t>ELIGIBLE_TEXT</a:t></a:r></a:p>" ) +
            fallback( "<a:p><a:r><a:t>FALLBACK_TEXT</a:t></a:r></a:p>" ) ) +
        "</p:txBody></p:sp>";

    ImpressRun aRun;
    aRun.parse( impressDocument( "", sShape ) );

    EXPECT_TRUE( aRun.hasShapeText( "ELIGIBLE_TEXT" ) )
        << "eligible text-body paragraph missing";
    EXPECT_FALSE( aRun.hasShapeText( "FALLBACK_TEXT" ) )
        << "Fallback text-body paragraph leaked";
}
