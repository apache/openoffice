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

// Parser-level MCE integration tests for the Writer DOCX import path.
//
// Unlike mce_alternatecontext_test.cxx (which constructs
// MceAlternateContext directly with bare tokens), these tests feed real
// XML through the actual SAX FastParser, the production
// OOXMLFastTokenHandler and the production Writer handler tree
// (OOXMLFastDocumentHandler -> generated OOXMLFastContextHandler tree ->
// MCE interception in OOXMLFastContextHandler::createFastChildContext).
// Text reaching the recording writerfilter::Stream is the same text the
// DomainMapper would receive in production.

#include "gtest/gtest.h"

#include <string>

#include <com/sun/star/uno/XComponentContext.hpp>
#include <com/sun/star/lang/XMultiComponentFactory.hpp>
#include <com/sun/star/lang/XSingleComponentFactory.hpp>
#include <com/sun/star/xml/sax/XFastParser.hpp>
#include <com/sun/star/xml/sax/XFastDocumentHandler.hpp>
#include <com/sun/star/xml/sax/XFastTokenHandler.hpp>
#include <com/sun/star/xml/sax/InputSource.hpp>
#include <com/sun/star/io/XInputStream.hpp>
#include <comphelper/seqstream.hxx>
#include <cppuhelper/shlib.hxx>
#include <rtl/ustring.hxx>

#include <resourcemodel/WW8ResourceModel.hxx>

// Namespace token ids as generated into
// CustomTarget/writerfilter/source/ooxml/OOXMLnamespaceids.hxx from
// writerfilter/source/ooxml/model.xml (via namespaceids.xsl, numbering
// sourced from oox/source/token/namespaces.txt). Duplicated here because
// that generated header is not delivered to inc/ and including it would
// make this test depend on writerfilter's CustomTarget build phase,
// which module build order does not guarantee. Values are append-only;
// if the model gains a namespace, update this list (parser tests fail
// loudly on mismatch because production token comparisons would break).
namespace writerfilter_test_ns {
const sal_uInt32 NS_xml = 65536;
const sal_uInt32 NS_relationships = 655360;
const sal_uInt32 NS_office = 1572864;
const sal_uInt32 NS_theme = 720896;
const sal_uInt32 NS_wordprocessingDrawing = 1376256;
const sal_uInt32 NS_drawingml = 983040;
const sal_uInt32 NS_vml = 1441792;
const sal_uInt32 NS_picture = 1245184;
const sal_uInt32 NS_vml_wordprocessingDrawing = 1703936;
const sal_uInt32 NS_wordprocessingml = 786432;
const sal_uInt32 NS_math = 589824;
const sal_uInt32 NS_schemaLibrary = 131072;
const sal_uInt32 NS_sprm = 2162688;
const sal_uInt32 NS_markupCompat = 2228224;
} // namespace writerfilter_test_ns

#include "OOXMLFastDocumentHandler.hxx"
#include "OOXMLFastTokenHandler.hxx"
#include "OOXMLDocumentImpl.hxx"

using namespace ::com::sun::star;

// Set by mce_main.cxx (the bootstrap context with the types registry
// already registered).
extern ::com::sun::star::uno::Reference< ::com::sun::star::uno::XComponentContext > g_mceTestContext;

namespace {

// writerfilter::Stream stub recording all text reaching the stream.
class RecordingStream : public writerfilter::Stream
{
public:
    std::string maText;

    void startSectionGroup() override {}
    void endSectionGroup() override {}
    void startParagraphGroup() override {}
    void endParagraphGroup() override {}
    void startCharacterGroup() override {}
    void endCharacterGroup() override {}
    void startShape( uno::Reference< drawing::XShape > ) override {}
    void endShape() override {}
    void text( const sal_uInt8* data, size_t len ) override
    {
        maText.append( reinterpret_cast< const char* >( data ), len );
    }
    void utext( const sal_uInt8* data, size_t len ) override
    {
        // utext carries sal_Unicode units; len is the character count.
        ::rtl::OUString aStr( reinterpret_cast< const sal_Unicode* >( data ),
                              static_cast< sal_Int32 >( len ) );
        maText += ::rtl::OUStringToOString( aStr, RTL_TEXTENCODING_UTF8 ).getStr();
    }
    void props( writerfilter::Reference< writerfilter::Properties >::Pointer_t ) override {}
    void table( Id,
                writerfilter::Reference< writerfilter::Table >::Pointer_t ) override {}
    void substream( Id,
                    writerfilter::Reference< writerfilter::Stream >::Pointer_t ) override {}
    void info( const std::string& ) override {}

    bool contains( const char* pNeedle ) const
    {
        return maText.find( pNeedle ) != std::string::npos;
    }
};

const char* const kW = "http://schemas.openxmlformats.org/wordprocessingml/2006/main";
const char* const kMc = "http://schemas.openxmlformats.org/markup-compatibility/2006";

std::string para( const char* pText )
{
    return std::string( "<w:p><w:r><w:t>" ) + pText + "</w:t></w:r></w:p>";
}

// Wraps body content in a document. pDocAttrs go on <w:document>.
std::string document( const std::string& rDocAttrs, const std::string& rBody )
{
    return std::string(
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<w:document xmlns:w=\"") + kW + "\" xmlns:mc=\"" + kMc + "\"" +
        rDocAttrs + "><w:body>" + rBody + "</w:body></w:document>";
}

// Runs the full production Writer parse path over rXml and returns all
// text that reached the recording stream.
std::string parseWriterXml( const std::string& rXml )
{
  try
  {
    uno::Reference< uno::XComponentContext > xContext = g_mceTestContext;
    EXPECT_TRUE( xContext.is() ) << "bootstrap component context missing";

    RecordingStream aStream;
    writerfilter::ooxml::OOXMLStream::Pointer_t pNullStream;
    writerfilter::ooxml::OOXMLDocumentImpl aDocument( pNullStream );

    uno::Reference< xml::sax::XFastDocumentHandler > xDocHandler(
        new writerfilter::ooxml::OOXMLFastDocumentHandler(
            xContext, &aStream, &aDocument ) );

    // The bare bootstrap context used by mce_main.cxx has no services
    // registry, so com.sun.star.xml.sax.FastParser cannot be created via
    // the service manager. Load its factory directly from fastsax.uno.so
    // (the same library the production service registration points to).
    uno::Reference< lang::XMultiComponentFactory > xSMgr(
        xContext->getServiceManager(), uno::UNO_QUERY_THROW );
    uno::Reference< lang::XMultiServiceFactory > xMSF( xSMgr, uno::UNO_QUERY_THROW );
    uno::Reference< uno::XInterface > xFactory = ::cppu::loadSharedLibComponentFactory(
        ::rtl::OUString( RTL_CONSTASCII_USTRINGPARAM( "fastsax.uno" ) ),
        ::rtl::OUString(),
        ::rtl::OUString( RTL_CONSTASCII_USTRINGPARAM(
            "com.sun.star.comp.extensions.xml.sax.FastParser" ) ),
        xMSF,
        uno::Reference< registry::XRegistryKey >() );
    uno::Reference< lang::XSingleComponentFactory > xFactorySCF( xFactory, uno::UNO_QUERY_THROW );
    uno::Reference< xml::sax::XFastParser > xParser(
        xFactorySCF->createInstanceWithContext( xContext ),
        uno::UNO_QUERY_THROW );

    // Register exactly the namespaces the production (generated)
    // OOXMLStreamImpl::getFastParser() registers, including the
    // markup-compatibility namespace added via model.xml.
    using namespace writerfilter_test_ns;
    xParser->registerNamespace( ::rtl::OUString( RTL_CONSTASCII_USTRINGPARAM( "http://www.w3.org/XML/1998/namespace" ) ), NS_xml );
    xParser->registerNamespace( ::rtl::OUString( RTL_CONSTASCII_USTRINGPARAM( "http://schemas.openxmlformats.org/officeDocument/2006/relationships" ) ), NS_relationships );
    xParser->registerNamespace( ::rtl::OUString( RTL_CONSTASCII_USTRINGPARAM( "urn:schemas-microsoft-com:office:office" ) ), NS_office );
    xParser->registerNamespace( ::rtl::OUString( RTL_CONSTASCII_USTRINGPARAM( "http://schemas.openxmlformats.org/officeDocument/2006/relationships/theme" ) ), NS_theme );
    xParser->registerNamespace( ::rtl::OUString( RTL_CONSTASCII_USTRINGPARAM( "http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing" ) ), NS_wordprocessingDrawing );
    xParser->registerNamespace( ::rtl::OUString( RTL_CONSTASCII_USTRINGPARAM( "http://schemas.openxmlformats.org/drawingml/2006/main" ) ), NS_drawingml );
    xParser->registerNamespace( ::rtl::OUString( RTL_CONSTASCII_USTRINGPARAM( "urn:schemas-microsoft-com:vml" ) ), NS_vml );
    xParser->registerNamespace( ::rtl::OUString( RTL_CONSTASCII_USTRINGPARAM( "http://schemas.openxmlformats.org/drawingml/2006/picture" ) ), NS_picture );
    xParser->registerNamespace( ::rtl::OUString( RTL_CONSTASCII_USTRINGPARAM( "urn:schemas-microsoft-com:office:word" ) ), NS_vml_wordprocessingDrawing );
    xParser->registerNamespace( ::rtl::OUString( RTL_CONSTASCII_USTRINGPARAM( "http://schemas.openxmlformats.org/wordprocessingml/2006/main" ) ), NS_wordprocessingml );
    xParser->registerNamespace( ::rtl::OUString( RTL_CONSTASCII_USTRINGPARAM( "http://schemas.openxmlformats.org/officeDocument/2006/math" ) ), NS_math );
    xParser->registerNamespace( ::rtl::OUString( RTL_CONSTASCII_USTRINGPARAM( "http://schemas.openxmlformats.org/schemaLibrary/2006/main" ) ), NS_schemaLibrary );
    xParser->registerNamespace( ::rtl::OUString( RTL_CONSTASCII_USTRINGPARAM( "http://sprm" ) ), NS_sprm );
    xParser->registerNamespace( ::rtl::OUString( RTL_CONSTASCII_USTRINGPARAM( "http://schemas.openxmlformats.org/markup-compatibility/2006" ) ), NS_markupCompat );

    xParser->setFastDocumentHandler( xDocHandler );
    xParser->setTokenHandler(
        uno::Reference< xml::sax::XFastTokenHandler >(
            new writerfilter::ooxml::OOXMLFastTokenHandler( xContext ) ) );

    uno::Sequence< sal_Int8 > aBytes( static_cast< sal_Int32 >( rXml.size() ) );
    for ( size_t i = 0; i < rXml.size(); ++i )
        aBytes[i] = static_cast< sal_Int8 >( rXml[i] );

    xml::sax::InputSource aSource;
    aSource.aInputStream.set( new comphelper::SequenceInputStream( aBytes ) );

    try
    {
        xParser->parseStream( aSource );
    }
    catch ( const uno::Exception& e )
    {
        ADD_FAILURE() << "parseStream threw: "
                      << ::rtl::OUStringToOString( e.Message, RTL_TEXTENCODING_UTF8 ).getStr();
    }

    return aStream.maText;
  }
  catch ( const uno::Exception& e )
  {
    ADD_FAILURE() << "UNO exception in Writer parse setup: "
                  << ::rtl::OUStringToOString( e.Message, RTL_TEXTENCODING_UTF8 ).getStr();
    return std::string();
  }
  catch ( const std::exception& e )
  {
    ADD_FAILURE() << "std::exception in Writer parse setup: " << e.what();
    return std::string();
  }
  catch ( ... )
  {
    ADD_FAILURE() << "unknown exception in Writer parse setup";
    return std::string();
  }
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

} // anonymous namespace

// R01 (fixture R01_eligible_choice_then_fallback): eligible Choice wins,
// Fallback must not appear. xmlns:w is inherited from <w:document>.
TEST(MceWriterParserTest, R01EligibleChoiceSuppressesFallback)
{
    std::string sXml = document( " mc:Ignorable=\"w14 wp14\"",
        alternateContent(
            choice( "w", para( "ELIGIBLE_CHOICE_CONTENT" ) ) +
            "<mc:Fallback>" + para( "FALLBACK_CONTENT_SHOULD_NOT_APPEAR" ) +
            "</mc:Fallback>" ) );

    std::string sText = parseWriterXml( sXml );
    EXPECT_TRUE( sText.find( "ELIGIBLE_CHOICE_CONTENT" ) != std::string::npos )
        << "eligible Choice content missing; stream text: " << sText;
    EXPECT_EQ( std::string::npos, sText.find( "FALLBACK_CONTENT_SHOULD_NOT_APPEAR" ) )
        << "Fallback content leaked; stream text: " << sText;
}

// No eligible Choice (required prefix unbound) -> Fallback is selected.
TEST(MceWriterParserTest, NoEligibleChoiceSelectsFallback)
{
    std::string sXml = document( "",
        alternateContent(
            choice( "w14", para( "INELIGIBLE_CHOICE_BAD" ) ) +
            "<mc:Fallback>" + para( "FALLBACK_SELECTED_TEXT" ) +
            "</mc:Fallback>" ) );

    std::string sText = parseWriterXml( sXml );
    EXPECT_TRUE( sText.find( "FALLBACK_SELECTED_TEXT" ) != std::string::npos )
        << "Fallback content missing; stream text: " << sText;
    EXPECT_EQ( std::string::npos, sText.find( "INELIGIBLE_CHOICE_BAD" ) )
        << "ineligible Choice leaked; stream text: " << sText;
}

// First eligible Choice wins; later eligible Choice and Fallback rejected.
TEST(MceWriterParserTest, FirstEligibleChoiceWins)
{
    std::string sXml = document( "",
        alternateContent(
            choice( "w", para( "FIRST_ELIGIBLE_TEXT" ) ) +
            choice( "w", para( "SECOND_ELIGIBLE_BAD" ) ) +
            "<mc:Fallback>" + para( "FALLBACK_BAD" ) + "</mc:Fallback>" ) );

    std::string sText = parseWriterXml( sXml );
    EXPECT_TRUE( sText.find( "FIRST_ELIGIBLE_TEXT" ) != std::string::npos )
        << "first eligible Choice missing; stream text: " << sText;
    EXPECT_EQ( std::string::npos, sText.find( "SECOND_ELIGIBLE_BAD" ) )
        << "second Choice leaked; stream text: " << sText;
    EXPECT_EQ( std::string::npos, sText.find( "FALLBACK_BAD" ) )
        << "Fallback leaked; stream text: " << sText;
}

// Ineligible Choice followed by eligible Choice -> second one selected.
TEST(MceWriterParserTest, IneligibleThenEligibleChoice)
{
    std::string sXml = document( "",
        alternateContent(
            choice( "w14", para( "FIRST_INELIGIBLE_BAD" ) ) +
            choice( "w", para( "SECOND_ELIGIBLE_TEXT" ) ) +
            "<mc:Fallback>" + para( "FALLBACK_BAD" ) + "</mc:Fallback>" ) );

    std::string sText = parseWriterXml( sXml );
    EXPECT_TRUE( sText.find( "SECOND_ELIGIBLE_TEXT" ) != std::string::npos )
        << "second (eligible) Choice missing; stream text: " << sText;
    EXPECT_EQ( std::string::npos, sText.find( "FIRST_INELIGIBLE_BAD" ) )
        << "ineligible Choice leaked; stream text: " << sText;
    EXPECT_EQ( std::string::npos, sText.find( "FALLBACK_BAD" ) )
        << "Fallback leaked; stream text: " << sText;
}

// Nested AlternateContent inside a selected Choice is processed with
// independent state; its Fallback sibling is suppressed by the nested router.
TEST(MceWriterParserTest, NestedAlternateContentInSelectedBranch)
{
    std::string sNested = alternateContent(
        choice( "w", para( "NESTED_INNER_TEXT" ) ) +
        "<mc:Fallback>" + para( "NESTED_FALLBACK_BAD" ) + "</mc:Fallback>" );

    std::string sXml = document( "",
        alternateContent(
            choice( "w", para( "OUTER_CHOICE_TEXT" ) + sNested ) +
            "<mc:Fallback>" + para( "OUTER_FALLBACK_BAD" ) + "</mc:Fallback>" ) );

    std::string sText = parseWriterXml( sXml );
    EXPECT_TRUE( sText.find( "OUTER_CHOICE_TEXT" ) != std::string::npos )
        << "outer Choice content missing; stream text: " << sText;
    EXPECT_TRUE( sText.find( "NESTED_INNER_TEXT" ) != std::string::npos )
        << "nested eligible content missing; stream text: " << sText;
    EXPECT_EQ( std::string::npos, sText.find( "NESTED_FALLBACK_BAD" ) )
        << "nested Fallback leaked; stream text: " << sText;
    EXPECT_EQ( std::string::npos, sText.find( "OUTER_FALLBACK_BAD" ) )
        << "outer Fallback leaked; stream text: " << sText;
}

// Nested AlternateContent inside an *unselected* Choice must be fully
// suppressed (it must not independently select its own eligible branch).
TEST(MceWriterParserTest, NestedAlternateContentInUnselectedBranchSuppressed)
{
    std::string sNested = alternateContent(
        choice( "w", para( "NESTED_UNSELECTED_BAD" ) ) +
        "<mc:Fallback>" + para( "NESTED_UNSELECTED_FALLBACK_BAD" ) +
        "</mc:Fallback>" );

    std::string sXml = document( "",
        alternateContent(
            choice( "w14", para( "OUTER_INELIGIBLE_BAD" ) + sNested ) +
            choice( "w", para( "OUTER_ELIGIBLE_TEXT" ) ) +
            "<mc:Fallback>" + para( "OUTER_FALLBACK_BAD" ) + "</mc:Fallback>" ) );

    std::string sText = parseWriterXml( sXml );
    EXPECT_TRUE( sText.find( "OUTER_ELIGIBLE_TEXT" ) != std::string::npos )
        << "outer eligible Choice missing; stream text: " << sText;
    EXPECT_EQ( std::string::npos, sText.find( "OUTER_INELIGIBLE_BAD" ) )
        << "ineligible outer Choice leaked; stream text: " << sText;
    EXPECT_EQ( std::string::npos, sText.find( "NESTED_UNSELECTED_BAD" ) )
        << "nested content in unselected branch leaked; stream text: " << sText;
    EXPECT_EQ( std::string::npos, sText.find( "NESTED_UNSELECTED_FALLBACK_BAD" ) )
        << "nested Fallback in unselected branch leaked; stream text: " << sText;
}

// AlternateContent inside a table cell (w:tc parent context in the
// generated handler tree, below w:tbl/w:tr).
TEST(MceWriterParserTest, AlternateContentInsideTableCell)
{
    std::string sCell = std::string( "<w:tbl><w:tr><w:tc>" ) +
        alternateContent(
            choice( "w", para( "TABLE_CELL_ELIGIBLE_TEXT" ) ) +
            "<mc:Fallback>" + para( "TABLE_CELL_FALLBACK_BAD" ) +
            "</mc:Fallback>" ) +
        "</w:tc></w:tr></w:tbl>" +
        para( "AFTER_TABLE_TEXT" );

    std::string sXml = document( "", sCell );

    std::string sText = parseWriterXml( sXml );
    EXPECT_TRUE( sText.find( "TABLE_CELL_ELIGIBLE_TEXT" ) != std::string::npos )
        << "table-cell eligible content missing; stream text: " << sText;
    EXPECT_EQ( std::string::npos, sText.find( "TABLE_CELL_FALLBACK_BAD" ) )
        << "table-cell Fallback leaked; stream text: " << sText;
    EXPECT_TRUE( sText.find( "AFTER_TABLE_TEXT" ) != std::string::npos )
        << "content after table missing; stream text: " << sText;
}

// Namespace declared on the Choice element itself (not on any ancestor):
// Requires must resolve against the Choice's own declarations. The outer
// document uses the default namespace for wordprocessingml elements, so
// prefix "w" is bound *only* on mc:Choice; the w:p/w:t inside the Choice
// still tokenize via the parser's Choice-local definition.
TEST(MceWriterParserTest, NamespaceDeclaredOnChoiceItself)
{
    std::string sChoiceLocalNs = std::string( " xmlns:w=\"" ) + kW + "\"";
    std::string sXml =
        std::string( "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n" ) +
        "<document xmlns=\"" + kW + "\" xmlns:mc=\"" + kMc + "\">" +
        "<body>" +
        alternateContent(
            choice( "w", para( "CHOICE_LOCAL_NS_TEXT" ), sChoiceLocalNs ) +
            // Fallback needs its own w binding: the Choice-local one is
            // out of scope here (the document must stay well-formed).
            "<mc:Fallback" + sChoiceLocalNs + ">" + para( "CHOICE_LOCAL_FALLBACK_BAD" ) +
            "</mc:Fallback>" ) +
        "</body></document>";

    std::string sText = parseWriterXml( sXml );
    EXPECT_TRUE( sText.find( "CHOICE_LOCAL_NS_TEXT" ) != std::string::npos )
        << "Choice-local-namespace content missing; stream text: " << sText;
    EXPECT_EQ( std::string::npos, sText.find( "CHOICE_LOCAL_FALLBACK_BAD" ) )
        << "Fallback leaked; stream text: " << sText;
}

// Namespace inherited from an intermediate ancestor (body), not from
// the root element: Requires="w" must resolve via the body binding.
// Root/body use the default namespace so prefix "w" is bound only on body.
TEST(MceWriterParserTest, InheritedFromBodyAncestor)
{
    std::string sXml =
        std::string( "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n" ) +
        "<document xmlns=\"" + kW + "\" xmlns:mc=\"" + kMc + "\">" +
        "<body xmlns:w=\"" + kW + "\">" +
        alternateContent(
            choice( "w", para( "INHERITED_BODY_NS_TEXT" ) ) +
            "<mc:Fallback>" + para( "INHERITED_FALLBACK_BAD" ) +
            "</mc:Fallback>" ) +
        "</body></document>";

    std::string sText = parseWriterXml( sXml );
    EXPECT_TRUE( sText.find( "INHERITED_BODY_NS_TEXT" ) != std::string::npos )
        << "inherited-namespace content missing; stream text: " << sText;
    EXPECT_EQ( std::string::npos, sText.find( "INHERITED_FALLBACK_BAD" ) )
        << "Fallback leaked; stream text: " << sText;
}

// Ordinary Writer content immediately after AlternateContent still works.
TEST(MceWriterParserTest, OrdinaryContentAfterAlternateContent)
{
    std::string sXml = document( "",
        alternateContent(
            choice( "w", para( "ELIGIBLE_TEXT" ) ) +
            "<mc:Fallback>" + para( "FALLBACK_BAD" ) + "</mc:Fallback>" ) +
        para( "AFTER_ALTERNATE_CONTENT_TEXT" ) );

    std::string sText = parseWriterXml( sXml );
    EXPECT_TRUE( sText.find( "ELIGIBLE_TEXT" ) != std::string::npos )
        << "eligible content missing; stream text: " << sText;
    EXPECT_EQ( std::string::npos, sText.find( "FALLBACK_BAD" ) )
        << "Fallback leaked; stream text: " << sText;
    EXPECT_TRUE( sText.find( "AFTER_ALTERNATE_CONTENT_TEXT" ) != std::string::npos )
        << "trailing content missing; stream text: " << sText;
}

// Exact R10 regression (D.5.7AG): verbatim XML from
// audit/ms-odrawxml-d5.7/fixtures/R10_empty_choice_content/word/document.xml
// (whitespace/comment preserved). Semantics: the eligible Choice is
// EMPTY (comment only) and must still count as selected, so the
// Fallback must be suppressed and the following paragraph imported.
// Note: the fixture contains no ELIGIBLE_CHOICE_CONTENT text (the
// Choice is empty); expected output is AFTER_EMPTY_CHOICE only.
TEST(MceWriterParserTest, R10ExactEmptyEligibleChoice)
{
    const char* const sXml =
        "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n"
        "<w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\"\n"
        "            xmlns:mc=\"http://schemas.openxmlformats.org/markup-compatibility/2006\"\n"
        "            mc:Ignorable=\"w14 wp14\">\n"
        "  <w:body>\n"
        "    <mc:AlternateContent>\n"
        "      <mc:Choice Requires=\"w\">\n"
        "        <!-- Empty Choice content -->\n"
        "      </mc:Choice>\n"
        "      <mc:Fallback>\n"
        "        <w:p>\n"
        "          <w:r>\n"
        "            <w:t>FALLBACK_SHOULD_NOT_APPEAR</w:t>\n"
        "          </w:r>\n"
        "        </w:p>\n"
        "      </mc:Fallback>\n"
        "    </mc:AlternateContent>\n"
        "    <w:p>\n"
        "      <w:r>\n"
        "        <w:t>AFTER_EMPTY_CHOICE</w:t>\n"
        "      </w:r>\n"
        "    </w:p>\n"
        "  </w:body>\n"
        "</w:document>";

    std::string sText = parseWriterXml( sXml );
    EXPECT_TRUE( sText.find( "AFTER_EMPTY_CHOICE" ) != std::string::npos )
        << "content after empty eligible Choice missing; stream text: " << sText;
    EXPECT_EQ( std::string::npos, sText.find( "FALLBACK_SHOULD_NOT_APPEAR" ) )
        << "Fallback leaked after empty eligible Choice; stream text: " << sText;
}

// An EMPTY ineligible Choice must not block a later eligible Choice.
TEST(MceWriterParserTest, EmptyIneligibleThenEligibleChoice)
{
    std::string sXml = document( "",
        alternateContent(
            "<mc:Choice Requires=\"w14\"></mc:Choice>" +
            choice( "w", para( "SECOND_ELIGIBLE_TEXT" ) ) +
            "<mc:Fallback>" + para( "FALLBACK_BAD" ) + "</mc:Fallback>" ) );

    std::string sText = parseWriterXml( sXml );
    EXPECT_TRUE( sText.find( "SECOND_ELIGIBLE_TEXT" ) != std::string::npos )
        << "eligible Choice after empty ineligible Choice missing; stream text: " << sText;
    EXPECT_EQ( std::string::npos, sText.find( "FALLBACK_BAD" ) )
        << "Fallback leaked; stream text: " << sText;
}

// No eligible Choice and no Fallback: nothing from AlternateContent.
TEST(MceWriterParserTest, NoEligibleNoFallback)
{
    std::string sXml = document( "",
        alternateContent(
            choice( "w14", para( "INELIGIBLE_ONLY_BAD" ) ) ) +
        para( "AFTER_AC_TEXT" ) );

    std::string sText = parseWriterXml( sXml );
    EXPECT_EQ( std::string::npos, sText.find( "INELIGIBLE_ONLY_BAD" ) )
        << "ineligible Choice leaked; stream text: " << sText;
    EXPECT_TRUE( sText.find( "AFTER_AC_TEXT" ) != std::string::npos )
        << "trailing content missing; stream text: " << sText;
}

// Nested AlternateContent inside a SELECTED Fallback: inner eligible
// content is imported, inner Fallback suppressed.
TEST(MceWriterParserTest, NestedAlternateContentInSelectedFallback)
{
    std::string sNested = alternateContent(
        choice( "w", para( "NESTED_FB_INNER_TEXT" ) ) +
        "<mc:Fallback>" + para( "NESTED_FB_FALLBACK_BAD" ) + "</mc:Fallback>" );

    std::string sXml = document( "",
        alternateContent(
            choice( "w14", para( "OUTER_INELIGIBLE_BAD" ) ) +
            "<mc:Fallback>" + para( "OUTER_FALLBACK_TEXT" ) + sNested +
            "</mc:Fallback>" ) );

    std::string sText = parseWriterXml( sXml );
    EXPECT_TRUE( sText.find( "OUTER_FALLBACK_TEXT" ) != std::string::npos )
        << "selected Fallback content missing; stream text: " << sText;
    EXPECT_TRUE( sText.find( "NESTED_FB_INNER_TEXT" ) != std::string::npos )
        << "nested eligible content in Fallback missing; stream text: " << sText;
    EXPECT_EQ( std::string::npos, sText.find( "OUTER_INELIGIBLE_BAD" ) )
        << "ineligible Choice leaked; stream text: " << sText;
    EXPECT_EQ( std::string::npos, sText.find( "NESTED_FB_FALLBACK_BAD" ) )
        << "nested Fallback leaked; stream text: " << sText;
}

// Requires with multiple prefixes: eligible only when ALL prefixes are
// bound to supported namespaces. First AC: both bound+supported ->
// selected. Second AC: one unbound -> ineligible, Fallback selected.
TEST(MceWriterParserTest, MultipleRequiresPrefixes)
{
    std::string sXml = document( " xmlns:x14=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\"",
        alternateContent(
            choice( "w x14", para( "MULTI_REQ_ELIGIBLE_TEXT" ) ) +
            "<mc:Fallback>" + para( "MULTI_REQ_FALLBACK1_BAD" ) + "</mc:Fallback>" ) +
        alternateContent(
            choice( "w nosuchns", para( "MULTI_REQ_UNBOUND_BAD" ) ) +
            "<mc:Fallback>" + para( "MULTI_REQ_FALLBACK2_TEXT" ) + "</mc:Fallback>" ) );

    std::string sText = parseWriterXml( sXml );
    EXPECT_TRUE( sText.find( "MULTI_REQ_ELIGIBLE_TEXT" ) != std::string::npos )
        << "multi-prefix eligible content missing; stream text: " << sText;
    EXPECT_TRUE( sText.find( "MULTI_REQ_FALLBACK2_TEXT" ) != std::string::npos )
        << "Fallback after unbound-prefix Choice missing; stream text: " << sText;
    EXPECT_EQ( std::string::npos, sText.find( "MULTI_REQ_FALLBACK1_BAD" ) )
        << "first Fallback leaked; stream text: " << sText;
    EXPECT_EQ( std::string::npos, sText.find( "MULTI_REQ_UNBOUND_BAD" ) )
        << "unbound-prefix Choice leaked; stream text: " << sText;
}
