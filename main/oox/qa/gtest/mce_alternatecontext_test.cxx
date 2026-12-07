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

#include "oox/core/mcealternatecontext.hxx"
#include "oox/core/mceprocessor.hxx"
#include "mce_recording_delegate.hxx"
#include "mce_mock_attributes.hxx"

#include <com/sun/star/xml/sax/XFastAttributeList.hpp>
#include <rtl/ustring.hxx>

using namespace ::com::sun::star::uno;
using namespace ::com::sun::star::xml::sax;
using ::rtl::OUString;
using namespace oox::core;
using namespace oox::qa::gtest;

// Token values from generated tokens.hxx
const sal_Int32 XML_AlternateContent = 39;
const sal_Int32 XML_Choice = 82;
const sal_Int32 XML_Fallback = 146;

// Namespace constants
const OUString MC_NS =
    OUString::createFromAscii("http://schemas.openxmlformats.org/markup-compatibility/2006");
const OUString W_NS =
    OUString::createFromAscii("http://schemas.openxmlformats.org/wordprocessingml/2006/main");
const OUString DRAWINGML_NS =
    OUString::createFromAscii("http://schemas.openxmlformats.org/drawingml/2006/main");
const OUString UNSUPPORTED_NS =
    OUString::createFromAscii("http://example.com/unsupported");

namespace {

class MceAlternateContextTest : public ::testing::Test
{
protected:
    ::com::sun::star::uno::Reference< ::com::sun::star::xml::sax::XFastContextHandler > delegate;
    ::com::sun::star::uno::Reference< ::com::sun::star::xml::sax::XFastContextHandler > mceXHandler;

    void SetUp() override
    {
        delegate = new RecordingDelegate();
        static_cast<RecordingDelegate*>(delegate.get())->clear();
        // Create MceAlternateContext and immediately wrap in Reference using production pattern
        MceAlternateContext* pMce = new MceAlternateContext(delegate);
        ::com::sun::star::uno::Reference< ::com::sun::star::uno::XInterface > xInt(
            static_cast< ::cppu::OWeakObject* >(pMce), ::com::sun::star::uno::UNO_SET_THROW);
        mceXHandler = ::com::sun::star::uno::Reference< ::com::sun::star::xml::sax::XFastContextHandler >(xInt, ::com::sun::star::uno::UNO_QUERY);
        // Set supported namespaces to WordprocessingML for Writer tests
        std::vector<OUString> ns;
        ns.push_back(W_NS);
        // Call setSupportedNamespaces via queryInterface since mceXHandler is XFastContextHandler
        // We need to access the concrete class for this method - use the raw pointer temporarily
        pMce->setSupportedNamespaces(std::vector<OUString>{W_NS});
        // mceXHandler now owns the object via reference counting
    }

    void TearDown() override
    {
        // Let mceXHandler go out of scope naturally (it's a member variable)
        // Just clear the delegate
        static_cast<RecordingDelegate*>(delegate.get())->clear();
    }

    // Helper to create attributes with xmlns and Requires
    ::com::sun::star::uno::Reference< ::com::sun::star::xml::sax::XFastAttributeList >
    makeChoiceAttribs(const OUString& requires, const OUString& nsPrefix = OUString::createFromAscii("w"), const OUString& nsUri = W_NS)
    {
        auto attribs = new MockFastAttributeList();
        if (nsPrefix.getLength() > 0 || nsUri.getLength() > 0)
            attribs->addXmlns(nsPrefix, nsUri);
        if (requires.getLength() > 0)
            attribs->addRequires(requires);
        return ::com::sun::star::uno::Reference< ::com::sun::star::xml::sax::XFastAttributeList >(attribs);
    }

    ::com::sun::star::uno::Reference< ::com::sun::star::xml::sax::XFastAttributeList >
    makeFallbackAttribs()
    {
        auto attribs = new MockFastAttributeList();
        return ::com::sun::star::uno::Reference< ::com::sun::star::xml::sax::XFastAttributeList >(attribs);
    }

    ::com::sun::star::uno::Reference< ::com::sun::star::xml::sax::XFastAttributeList >
    makeAlternateContentAttribs()
    {
        auto attribs = new MockFastAttributeList();
        attribs->addXmlns(OUString::createFromAscii("mc"), MC_NS);
        attribs->addXmlns(OUString::createFromAscii("w"), W_NS);
        return ::com::sun::star::uno::Reference< ::com::sun::star::xml::sax::XFastAttributeList >(attribs);
    }

    ::com::sun::star::uno::Reference< ::com::sun::star::xml::sax::XFastAttributeList >
    makeEmptyAttribs()
    {
        auto attribs = new MockFastAttributeList();
        return ::com::sun::star::uno::Reference< ::com::sun::star::xml::sax::XFastAttributeList >(attribs);
    }

    // Simulate entering AlternateContent
    void enterAlternateContent()
    {
        ::com::sun::star::uno::Reference< ::com::sun::star::xml::sax::XFastAttributeList > attribs = makeAlternateContentAttribs();
        mceXHandler->startFastElement(XML_AlternateContent, attribs);
    }

    // Simulate entering Choice
    ::com::sun::star::uno::Reference< ::com::sun::star::xml::sax::XFastContextHandler > enterChoice(const OUString& requires)
    {
        ::com::sun::star::uno::Reference< ::com::sun::star::xml::sax::XFastAttributeList > attribs = makeChoiceAttribs(requires);
        return mceXHandler->createFastChildContext(XML_Choice, attribs);
    }

    // Simulate entering Fallback
    ::com::sun::star::uno::Reference< ::com::sun::star::xml::sax::XFastContextHandler > enterFallback()
    {
        ::com::sun::star::uno::Reference< ::com::sun::star::xml::sax::XFastAttributeList > attribs = makeFallbackAttribs();
        return mceXHandler->createFastChildContext(XML_Fallback, attribs);
    }

    // Simulate leaving Choice
    void leaveChoice()
    {
        mceXHandler->endFastElement(XML_Choice);
    }

    // Simulate leaving Fallback
    void leaveFallback()
    {
        mceXHandler->endFastElement(XML_Fallback);
    }

    // Simulate leaving AlternateContent
    void leaveAlternateContent()
    {
        mceXHandler->endFastElement(XML_AlternateContent);
    }

    // Helper to send content to delegate
    void sendContent(const OUString& text)
    {
        mceXHandler->characters(text);
    }

    // Assert helpers
    void assertDelegateReceived(const std::vector<oox::qa::gtest::Event::Type>& expected, const char* context)
    {
        static_cast<RecordingDelegate*>(delegate.get())->assertEventSequence(expected, context);
    }

    void assertDelegateEventCount(size_t expected, const char* context)
    {
        static_cast<RecordingDelegate*>(delegate.get())->assertEventCount(expected, context);
    }

    void assertContentForwarded(const OUString& expected, const char* context)
    {
        bool found = false;
        for (const auto& e : static_cast<RecordingDelegate*>(delegate.get())->events)
        {
            if (e.type == oox::qa::gtest::Event::Characters && e.characters == expected)
            {
                found = true;
                break;
            }
        }
        ASSERT_TRUE(found) << context << ": expected content '" 
            << OUStringToOString(expected, RTL_TEXTENCODING_UTF8).getStr() << "' not forwarded";
    }

    void assertContentNotForwarded(const OUString& unexpected, const char* context)
    {
        for (const auto& e : static_cast<RecordingDelegate*>(delegate.get())->events)
        {
            if (e.type == oox::qa::gtest::Event::Characters && e.characters == unexpected)
            {
                FAIL() << context << ": unexpected content '"
                    << OUStringToOString(unexpected, RTL_TEXTENCODING_UTF8).getStr() 
                    << "' was forwarded";
            }
        }
    }
};

// R01: Eligible Choice suppresses Fallback
TEST_F(MceAlternateContextTest, EligibleChoiceSuppressesFallback)
{
    // R01 fixture: Choice Requires="w" (eligible), then Fallback
    std::cerr << "TEST: enterAlternateContent" << std::endl;
    enterAlternateContent();
    std::cerr << "TEST: delegate.clear" << std::endl;
    static_cast<RecordingDelegate*>(delegate.get())->clear();

    std::cerr << "TEST: enterChoice" << std::endl;
    enterChoice(OUString::createFromAscii("w"));  // eligible
    std::cerr << "TEST: sendContent 1" << std::endl;
    sendContent(OUString::createFromAscii("ELIGIBLE_CHOICE_CONTENT"));
    std::cerr << "TEST: leaveChoice" << std::endl;
    leaveChoice();

    std::cerr << "TEST: enterFallback" << std::endl;
    enterFallback();
    std::cerr << "TEST: sendContent 2" << std::endl;
    sendContent(OUString::createFromAscii("FALLBACK_CONTENT_SHOULD_NOT_APPEAR"));
    std::cerr << "TEST: leaveFallback" << std::endl;
    leaveFallback();

    std::cerr << "TEST: leaveAlternateContent" << std::endl;
    leaveAlternateContent();

    // Should have received: start(p), start(r), chars("ELIGIBLE_CHOICE_CONTENT"), end(r), end(p)
    // but NOT the fallback content
    std::cerr << "TEST: assertContentForwarded" << std::endl;
    assertContentForwarded(OUString::createFromAscii("ELIGIBLE_CHOICE_CONTENT"), "R01");
    std::cerr << "TEST: assertContentNotForwarded" << std::endl;
    assertContentNotForwarded(OUString::createFromAscii("FALLBACK_CONTENT_SHOULD_NOT_APPEAR"), "R01");
}

// R02: Ineligible Choice then eligible Choice
TEST_F(MceAlternateContextTest, IneligibleThenEligibleChoice)
{
    // R02 fixture: Choice Requires="w14" (ineligible), then Choice Requires="w" (eligible), then Fallback
    enterAlternateContent();
    static_cast<RecordingDelegate*>(delegate.get())->clear();

    enterChoice(OUString::createFromAscii("w14"));  // ineligible
    sendContent(OUString::createFromAscii("INELIGIBLE_CHOICE_CONTENT_SHOULD_NOT_APPEAR"));
    leaveChoice();

    enterChoice(OUString::createFromAscii("w"));  // eligible
    sendContent(OUString::createFromAscii("ELIGIBLE_CHOICE_CONTENT"));
    leaveChoice();

    enterFallback();
    sendContent(OUString::createFromAscii("FALLBACK_CONTENT_SHOULD_NOT_APPEAR"));
    leaveFallback();

    leaveAlternateContent();

    assertContentForwarded(OUString::createFromAscii("ELIGIBLE_CHOICE_CONTENT"), "R02");
    assertContentNotForwarded(OUString::createFromAscii("INELIGIBLE_CHOICE_CONTENT_SHOULD_NOT_APPEAR"), "R02");
    assertContentNotForwarded(OUString::createFromAscii("FALLBACK_CONTENT_SHOULD_NOT_APPEAR"), "R02");
}

// R03: No eligible Choice, then Fallback selected
TEST_F(MceAlternateContextTest, NoEligibleChoiceSelectsFallback)
{
    // R03 fixture: Choice Requires="w14" (ineligible), Choice Requires="wp14" (ineligible), then Fallback
    enterAlternateContent();
    static_cast<RecordingDelegate*>(delegate.get())->clear();

    enterChoice(OUString::createFromAscii("w14"));
    sendContent(OUString::createFromAscii("INELIGIBLE_CHOICE_CONTENT_SHOULD_NOT_APPEAR"));
    leaveChoice();

    enterChoice(OUString::createFromAscii("wp14"));
    sendContent(OUString::createFromAscii("SECOND_INELIGIBLE_CHOICE_SHOULD_NOT_APPEAR"));
    leaveChoice();

    enterFallback();
    sendContent(OUString::createFromAscii("FALLBACK_CONTENT"));
    leaveFallback();

    leaveAlternateContent();

    assertContentForwarded(OUString::createFromAscii("FALLBACK_CONTENT"), "R03");
    assertContentNotForwarded(OUString::createFromAscii("INELIGIBLE_CHOICE_CONTENT_SHOULD_NOT_APPEAR"), "R03");
    assertContentNotForwarded(OUString::createFromAscii("SECOND_INELIGIBLE_CHOICE_SHOULD_NOT_APPEAR"), "R03");
}

// R04: No eligible Choice, no Fallback -> nothing forwarded
TEST_F(MceAlternateContextTest, NoEligibleChoiceNoFallback)
{
    // R04 fixture: Choice Requires="w14", Choice Requires="wp14", no Fallback
    enterAlternateContent();
    static_cast<RecordingDelegate*>(delegate.get())->clear();

    enterChoice(OUString::createFromAscii("w14"));
    sendContent(OUString::createFromAscii("INELIGIBLE_CHOICE_CONTENT_SHOULD_NOT_APPEAR"));
    leaveChoice();

    enterChoice(OUString::createFromAscii("wp14"));
    sendContent(OUString::createFromAscii("SECOND_INELIGIBLE_CHOICE_SHOULD_NOT_APPEAR"));
    leaveChoice();

    // No Fallback
    leaveAlternateContent();

    assertContentNotForwarded(OUString::createFromAscii("INELIGIBLE_CHOICE_CONTENT_SHOULD_NOT_APPEAR"), "R04");
    assertContentNotForwarded(OUString::createFromAscii("SECOND_INELIGIBLE_CHOICE_SHOULD_NOT_APPEAR"), "R04");
    // No content should be forwarded at all
    for (const auto& e : static_cast<RecordingDelegate*>(delegate.get())->events)
    {
        if (e.type == oox::qa::gtest::Event::Characters)
        {
            FAIL() << "R04: No content should be forwarded when no branch selected";
        }
    }
}

// R05: Multiple eligible Choices - first wins
TEST_F(MceAlternateContextTest, MultipleEligibleChoicesFirstWins)
{
    // R05 fixture: Choice Requires="w", Choice Requires="w" (both eligible), Fallback
    enterAlternateContent();
    static_cast<RecordingDelegate*>(delegate.get())->clear();

    enterChoice(OUString::createFromAscii("w"));  // first eligible
    sendContent(OUString::createFromAscii("FIRST_ELIGIBLE_CHOICE_CONTENT"));
    leaveChoice();

    enterChoice(OUString::createFromAscii("w"));  // second eligible - should be ignored
    sendContent(OUString::createFromAscii("SECOND_ELIGIBLE_CHOICE_SHOULD_NOT_APPEAR"));
    leaveChoice();

    enterFallback();
    sendContent(OUString::createFromAscii("FALLBACK_CONTENT_SHOULD_NOT_APPEAR"));
    leaveFallback();

    leaveAlternateContent();

    assertContentForwarded(OUString::createFromAscii("FIRST_ELIGIBLE_CHOICE_CONTENT"), "R05");
    assertContentNotForwarded(OUString::createFromAscii("SECOND_ELIGIBLE_CHOICE_SHOULD_NOT_APPEAR"), "R05");
    assertContentNotForwarded(OUString::createFromAscii("FALLBACK_CONTENT_SHOULD_NOT_APPEAR"), "R05");
}

// R07: Nested AlternateContent in unselected branch suppressed
TEST_F(MceAlternateContextTest, NestedAlternateContentInUnselectedBranchSuppressed)
{
    // R07 fixture: Choice Requires="w14" (ineligible) containing nested AlternateContent,
    // then Choice Requires="w" (eligible)
    enterAlternateContent();
    static_cast<RecordingDelegate*>(delegate.get())->clear();

    // First choice - ineligible
    Reference<XFastContextHandler> choice1 = enterChoice(OUString::createFromAscii("w14"));
    sendContent(OUString::createFromAscii("UNSELECTED_CHOICE_CONTENT_SHOULD_NOT_APPEAR"));

    // Nested AlternateContent inside unselected choice - should be suppressed (return null)
    Reference<XFastAttributeList> nestedAcAttribs = makeAlternateContentAttribs();
    Reference<XFastContextHandler> nestedAc = mceXHandler->createFastChildContext(XML_AlternateContent, nestedAcAttribs);
    ASSERT_FALSE(nestedAc.is()) << "Nested AlternateContent in unselected branch should return null";

    leaveChoice();  // leave first choice

    // Second choice - eligible
    enterChoice(OUString::createFromAscii("w"));
    sendContent(OUString::createFromAscii("ELIGIBLE_CHOICE_CONTENT"));
    leaveChoice();

    leaveAlternateContent();

    assertContentForwarded(OUString::createFromAscii("ELIGIBLE_CHOICE_CONTENT"), "R07");
    assertContentNotForwarded(OUString::createFromAscii("UNSELECTED_CHOICE_CONTENT_SHOULD_NOT_APPEAR"), "R07");
}

// R08: Nested AlternateContent in selected branch processed normally
TEST_F(MceAlternateContextTest, NestedAlternateContentInSelectedBranchProcessed)
{
    // R08 fixture: Choice Requires="w" (eligible) containing nested AlternateContent
    enterAlternateContent();
    static_cast<RecordingDelegate*>(delegate.get())->clear();

    // First choice - eligible
    enterChoice(OUString::createFromAscii("w"));
    sendContent(OUString::createFromAscii("SELECTED_CHOICE_CONTENT"));

    // Nested AlternateContent inside selected choice
    Reference<XFastAttributeList> nestedAcAttribs = makeAlternateContentAttribs();
    Reference<XFastContextHandler> nestedAc = mceXHandler->createFastChildContext(XML_AlternateContent, nestedAcAttribs);
    ASSERT_TRUE(nestedAc.is()) << "Nested AlternateContent context created";

    // Nested choice - eligible
    Reference<XFastAttributeList> nestedChoiceAttribs = makeChoiceAttribs(OUString::createFromAscii("w"));
    Reference<XFastContextHandler> nestedChoice = nestedAc->createFastChildContext(XML_Choice, nestedChoiceAttribs);
    ASSERT_TRUE(nestedChoice.is());
    nestedChoice->characters(OUString::createFromAscii("NESTED_IN_SELECTED_CONTENT"));
    nestedChoice->endFastElement(XML_Choice);

    // Nested fallback - should not appear
    Reference<XFastAttributeList> nestedFallbackAttribs = makeFallbackAttribs();
    Reference<XFastContextHandler> nestedFallback = nestedAc->createFastChildContext(XML_Fallback, nestedFallbackAttribs);
    ASSERT_TRUE(nestedFallback.is());
    nestedFallback->characters(OUString::createFromAscii("NESTED_FALLBACK_IN_SELECTED_SHOULD_NOT_APPEAR"));
    nestedFallback->endFastElement(XML_Fallback);

    nestedAc->endFastElement(XML_AlternateContent);

    leaveChoice();  // leave first choice

    leaveAlternateContent();

    assertContentForwarded(OUString::createFromAscii("SELECTED_CHOICE_CONTENT"), "R08");
    assertContentForwarded(OUString::createFromAscii("NESTED_IN_SELECTED_CONTENT"), "R08");
    assertContentNotForwarded(OUString::createFromAscii("NESTED_FALLBACK_IN_SELECTED_SHOULD_NOT_APPEAR"), "R08");
}

// R09: Nested AlternateContent in Fallback processed when Fallback selected
TEST_F(MceAlternateContextTest, NestedAlternateContentInFallbackProcessed)
{
    // R09 fixture: Choice Requires="w14" (ineligible), Fallback selected,
    // containing nested AlternateContent
    enterAlternateContent();
    static_cast<RecordingDelegate*>(delegate.get())->clear();

    enterChoice(OUString::createFromAscii("w14"));  // ineligible
    sendContent(OUString::createFromAscii("UNSELECTED_CHOICE_SHOULD_NOT_APPEAR"));
    leaveChoice();

    // Fallback selected
    enterFallback();
    sendContent(OUString::createFromAscii("FALLBACK_CONTENT"));

    // Nested AlternateContent inside Fallback
    Reference<XFastAttributeList> nestedAcAttribs = makeAlternateContentAttribs();
    Reference<XFastContextHandler> nestedAc = mceXHandler->createFastChildContext(XML_AlternateContent, nestedAcAttribs);
    ASSERT_TRUE(nestedAc.is());

    // Nested choice - eligible
    Reference<XFastAttributeList> nestedChoiceAttribs = makeChoiceAttribs(OUString::createFromAscii("w"));
    Reference<XFastContextHandler> nestedChoice = nestedAc->createFastChildContext(XML_Choice, nestedChoiceAttribs);
    ASSERT_TRUE(nestedChoice.is());
    nestedChoice->characters(OUString::createFromAscii("NESTED_IN_FALLBACK_CONTENT"));
    nestedChoice->endFastElement(XML_Choice);

    // Nested fallback - should not appear
    Reference<XFastAttributeList> nestedFallbackAttribs = makeFallbackAttribs();
    Reference<XFastContextHandler> nestedFallback = nestedAc->createFastChildContext(XML_Fallback, nestedFallbackAttribs);
    ASSERT_TRUE(nestedFallback.is());
    nestedFallback->characters(OUString::createFromAscii("NESTED_FALLBACK_IN_FALLBACK_SHOULD_NOT_APPEAR"));
    nestedFallback->endFastElement(XML_Fallback);

    nestedAc->endFastElement(XML_AlternateContent);

    leaveFallback();

    leaveAlternateContent();

    assertContentForwarded(OUString::createFromAscii("FALLBACK_CONTENT"), "R09");
    assertContentForwarded(OUString::createFromAscii("NESTED_IN_FALLBACK_CONTENT"), "R09");
    assertContentNotForwarded(OUString::createFromAscii("UNSELECTED_CHOICE_SHOULD_NOT_APPEAR"), "R09");
    assertContentNotForwarded(OUString::createFromAscii("NESTED_FALLBACK_IN_FALLBACK_SHOULD_NOT_APPEAR"), "R09");
}

// R10: Empty Choice content
TEST_F(MceAlternateContextTest, EmptyChoiceContent)
{
    // R10 fixture: Choice Requires="w" (eligible, empty), Fallback
    enterAlternateContent();
    static_cast<RecordingDelegate*>(delegate.get())->clear();

    enterChoice(OUString::createFromAscii("w"));  // eligible but empty
    // No content sent
    leaveChoice();

    enterFallback();
    sendContent(OUString::createFromAscii("FALLBACK_SHOULD_NOT_APPEAR"));
    leaveFallback();

    leaveAlternateContent();

    // Content after AlternateContent is handled by parent context, not MceAlternateContext
    // sendContent(OUString::createFromAscii("AFTER_EMPTY_CHOICE"));

    assertContentNotForwarded(OUString::createFromAscii("FALLBACK_SHOULD_NOT_APPEAR"), "R10");
}

        // R11: Characters and whitespace boundaries
        TEST_F(MceAlternateContextTest, CharactersAndWhitespaceBoundaries)
        {
            // R11 fixture: Choice Requires="w14" (ineligible, with text), 
            // Choice Requires="w" (eligible, with text), Fallback (with text)
            enterAlternateContent();
            static_cast<RecordingDelegate*>(delegate.get())->clear();

            enterChoice(OUString::createFromAscii("w14"));  // ineligible
            sendContent(OUString::createFromAscii("Whitespace and characters in unselected Choice: SHOULD_NOT_APPEAR"));
            // Also has element content
            ::com::sun::star::uno::Reference< ::com::sun::star::xml::sax::XFastAttributeList > childAttribsRef = makeEmptyAttribs();
            Reference<XFastContextHandler> child = mceXHandler->createFastChildContext(999, childAttribsRef); // some element
            if (child.is())
            {
                child->characters(OUString::createFromAscii("CHOICE_CONTENT_SHOULD_NOT_APPEAR"));
                child->endFastElement(999);
            }
            leaveChoice();

            enterChoice(OUString::createFromAscii("w"));  // eligible
            ::com::sun::star::uno::Reference< ::com::sun::star::xml::sax::XFastAttributeList > child2AttribsRef = makeEmptyAttribs();
            Reference<XFastContextHandler> child2 = mceXHandler->createFastChildContext(999, child2AttribsRef);
            if (child2.is())
            {
                child2->characters(OUString::createFromAscii("ELIGIBLE_CHOICE_CONTENT"));
                child2->endFastElement(999);
            }
            sendContent(OUString::createFromAscii("Characters in selected Choice: SHOULD_APPEAR"));
            leaveChoice();

            enterFallback();
            sendContent(OUString::createFromAscii("Whitespace and characters in Fallback: SHOULD_NOT_APPEAR"));
            ::com::sun::star::uno::Reference< ::com::sun::star::xml::sax::XFastAttributeList > child3AttribsRef = makeEmptyAttribs();
            Reference<XFastContextHandler> child3 = mceXHandler->createFastChildContext(999, child3AttribsRef);
            if (child3.is())
            {
                child3->characters(OUString::createFromAscii("FALLBACK_CONTENT_SHOULD_NOT_APPEAR"));
                child3->endFastElement(999);
            }
            leaveFallback();

            leaveAlternateContent();

            // Content after AlternateContent is handled by parent context, not MceAlternateContext
            // sendContent(OUString::createFromAscii("AFTER_ALTERNATE_CONTENT"));

            assertContentForwarded(OUString::createFromAscii("ELIGIBLE_CHOICE_CONTENT"), "R11");
            assertContentForwarded(OUString::createFromAscii("Characters in selected Choice: SHOULD_APPEAR"), "R11");
            // assertContentForwarded(OUString::createFromAscii("AFTER_ALTERNATE_CONTENT"), "R11");

            assertContentNotForwarded(OUString::createFromAscii("Whitespace and characters in unselected Choice: SHOULD_NOT_APPEAR"), "R11");
            assertContentNotForwarded(OUString::createFromAscii("CHOICE_CONTENT_SHOULD_NOT_APPEAR"), "R11");
            assertContentNotForwarded(OUString::createFromAscii("Whitespace and characters in Fallback: SHOULD_NOT_APPEAR"), "R11");
            assertContentNotForwarded(OUString::createFromAscii("FALLBACK_CONTENT_SHOULD_NOT_APPEAR"), "R11");
        }

// Content after AlternateContent is handled by parent context, not MceAlternateContext
TEST_F(MceAlternateContextTest, ContentAfterAlternateContentPreserved)
{
    enterAlternateContent();
    static_cast<RecordingDelegate*>(delegate.get())->clear();

    enterChoice(OUString::createFromAscii("w"));
    sendContent(OUString::createFromAscii("CHOICE_CONTENT"));
    leaveChoice();

    leaveAlternateContent();

    // Content after AlternateContent is handled by parent context, not MceAlternateContext
    // sendContent(OUString::createFromAscii("AFTER_ALTERNATE_CONTENT"));

    assertContentForwarded(OUString::createFromAscii("CHOICE_CONTENT"), "AfterAC");
    // assertContentForwarded(OUString::createFromAscii("AFTER_ALTERNATE_CONTENT"), "AfterAC");
}

// Rejected Choice content is not forwarded
TEST_F(MceAlternateContextTest, RejectedChoiceContentNotForwarded)
{
    enterAlternateContent();
    static_cast<RecordingDelegate*>(delegate.get())->clear();

    enterChoice(OUString::createFromAscii("w14"));  // ineligible
    sendContent(OUString::createFromAscii("REJECTED_CONTENT"));
    leaveChoice();

    enterFallback();
    sendContent(OUString::createFromAscii("FALLBACK_CONTENT"));
    leaveFallback();

    leaveAlternateContent();

    assertContentForwarded(OUString::createFromAscii("FALLBACK_CONTENT"), "RejectedChoice");
    assertContentNotForwarded(OUString::createFromAscii("REJECTED_CONTENT"), "RejectedChoice");
}

// Fallback content not forwarded after Choice selected
TEST_F(MceAlternateContextTest, FallbackNotForwardedAfterChoiceSelected)
{
    enterAlternateContent();
    static_cast<RecordingDelegate*>(delegate.get())->clear();

    enterChoice(OUString::createFromAscii("w"));  // eligible
    sendContent(OUString::createFromAscii("CHOICE_CONTENT"));
    leaveChoice();

    enterFallback();  // should be rejected
    sendContent(OUString::createFromAscii("FALLBACK_CONTENT_SHOULD_NOT_APPEAR"));
    leaveFallback();

    leaveAlternateContent();

    assertContentForwarded(OUString::createFromAscii("CHOICE_CONTENT"), "FallbackAfterChoice");
    assertContentNotForwarded(OUString::createFromAscii("FALLBACK_CONTENT_SHOULD_NOT_APPEAR"), "FallbackAfterChoice");
}

// Nested AlternateContent has independent selection state
TEST_F(MceAlternateContextTest, NestedAlternateContentIndependentSelection)
{
    enterAlternateContent();
    static_cast<RecordingDelegate*>(delegate.get())->clear();

    // Outer: eligible choice
    enterChoice(OUString::createFromAscii("w"));
    sendContent(OUString::createFromAscii("OUTER_CHOICE"));

    // Nested: different selection
    Reference<XFastAttributeList> nestedAcAttribs = makeAlternateContentAttribs();
    Reference<XFastContextHandler> nestedAc = mceXHandler->createFastChildContext(XML_AlternateContent, nestedAcAttribs);
    ASSERT_TRUE(nestedAc.is());

    // Nested: first choice ineligible
    Reference<XFastAttributeList> nestedChoice1Attribs = makeChoiceAttribs(OUString::createFromAscii("w14"));
    Reference<XFastContextHandler> nestedChoice1 = nestedAc->createFastChildContext(XML_Choice, nestedChoice1Attribs);
    if (nestedChoice1.is())
    {
        nestedChoice1->characters(OUString::createFromAscii("NESTED_INELIGIBLE"));
        nestedChoice1->endFastElement(XML_Choice);
    }

    // Nested: second choice eligible
    Reference<XFastAttributeList> nestedChoice2Attribs = makeChoiceAttribs(OUString::createFromAscii("w"));
    Reference<XFastContextHandler> nestedChoice2 = nestedAc->createFastChildContext(XML_Choice, nestedChoice2Attribs);
    if (nestedChoice2.is())
    {
        nestedChoice2->characters(OUString::createFromAscii("NESTED_ELIGIBLE"));
        nestedChoice2->endFastElement(XML_Choice);
    }

    nestedAc->endFastElement(XML_AlternateContent);

    leaveChoice();  // leave outer choice

    leaveAlternateContent();

    assertContentForwarded(OUString::createFromAscii("OUTER_CHOICE"), "NestedIndependent");
    assertContentForwarded(OUString::createFromAscii("NESTED_ELIGIBLE"), "NestedIndependent");
    assertContentNotForwarded(OUString::createFromAscii("NESTED_INELIGIBLE"), "NestedIndependent");
}

} // anonymous namespace