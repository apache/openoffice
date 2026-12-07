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

#include "oox/core/mceprocessor.hxx"
#include "mce_test_attributes.hxx"

#include <com/sun/star/xml/sax/XFastAttributeList.hpp>
#include <rtl/ustring.hxx>

using namespace ::com::sun::star::uno;
using namespace ::com::sun::star::xml::sax;
using ::rtl::OUString;
using namespace oox::core;
using namespace oox::qa::gtest;

namespace {

class MceProcessorTest : public ::testing::Test
{
protected:
    static const OUString MC_NS;
    static const OUString W_NS;
    static const OUString DRAWINGML_NS;
    static const OUString UNSUPPORTED_NS;

    TestFastAttributeList* testAttribs = nullptr;
    Reference<XFastAttributeList> attribsRef;

    void SetUp() override
    {
        testAttribs = new TestFastAttributeList();
        attribsRef = testAttribs->getReference();
    }

    void TearDown() override
    {
        delete testAttribs;
        testAttribs = nullptr;
        attribsRef.clear();
    }

    void resetAttribs()
    {
        delete testAttribs;
        testAttribs = new TestFastAttributeList();
        attribsRef = testAttribs->getReference();
    }
};

const OUString MceProcessorTest::MC_NS =
    OUString::createFromAscii("http://schemas.openxmlformats.org/markup-compatibility/2006");
const OUString MceProcessorTest::W_NS =
    OUString::createFromAscii("http://schemas.openxmlformats.org/wordprocessingml/2006/main");
const OUString MceProcessorTest::DRAWINGML_NS =
    OUString::createFromAscii("http://schemas.openxmlformats.org/drawingml/2006/main");
const OUString MceProcessorTest::UNSUPPORTED_NS =
    OUString::createFromAscii("http://example.com/unsupported");

// R03: Empty Requires is eligible per ECMA-376 §15.2.2
TEST_F(MceProcessorTest, EmptyRequiresIsEligible)
{
    testAttribs->addXmlns(OUString::createFromAscii("w"), W_NS);
    // No Requires attribute

    OUString requires;
    std::vector<std::pair<OUString, OUString>> prefixMap =
        MceProcessor::extractNamespaceDeclarations(attribsRef, requires);

    ASSERT_TRUE(requires.getLength() == 0) << "Requires should be empty";
    ASSERT_TRUE(MceProcessor::isChoiceEligible(requires, prefixMap))
        << "Empty Requires should be eligible";
}

// Unsupported namespace in Requires makes Choice ineligible
TEST_F(MceProcessorTest, UnsupportedNamespaceRejected)
{
    testAttribs->addXmlns(OUString::createFromAscii("u"), UNSUPPORTED_NS);
    testAttribs->addRequires(OUString::createFromAscii("u"));

    OUString requires;
    std::vector<std::pair<OUString, OUString>> prefixMap =
        MceProcessor::extractNamespaceDeclarations(attribsRef, requires);

    // extractNamespaceDeclarations returns the prefix "u", not the namespace URI
    ASSERT_EQ(OUString::createFromAscii("u"), requires) << "Requires should be prefix 'u'";
    ASSERT_FALSE(MceProcessor::isChoiceEligible(requires, prefixMap))
        << "Unsupported namespace should be ineligible";
}

// Unresolved prefix makes Choice ineligible
TEST_F(MceProcessorTest, UnresolvedPrefixRejected)
{
    // No xmlns declaration for prefix 'x'
    testAttribs->addRequires(OUString::createFromAscii("x"));

    OUString requires;
    std::vector<std::pair<OUString, OUString>> prefixMap =
        MceProcessor::extractNamespaceDeclarations(attribsRef, requires);

    ASSERT_EQ(OUString::createFromAscii("x"), requires);
    ASSERT_FALSE(MceProcessor::isChoiceEligible(requires, prefixMap))
        << "Unresolved prefix should be ineligible";
}

// Multiple required prefixes: all must be supported
TEST_F(MceProcessorTest, MultipleRequiredPrefixesAllMustBeSupported)
{
    // Set supported namespaces to include both WordprocessingML and DrawingML
    std::vector<OUString> supported;
    supported.push_back(W_NS);
    supported.push_back(DRAWINGML_NS);
    MceProcessor::setSupportedNamespaces(supported);

    testAttribs->addXmlns(OUString::createFromAscii("w"), W_NS);
    testAttribs->addXmlns(OUString::createFromAscii("d"), DRAWINGML_NS);
    testAttribs->addRequires(OUString::createFromAscii("w d"));

    OUString requires;
    std::vector<std::pair<OUString, OUString>> prefixMap =
        MceProcessor::extractNamespaceDeclarations(attribsRef, requires);

    ASSERT_TRUE(MceProcessor::isChoiceEligible(requires, prefixMap))
        << "Both w and d are supported";

    // Now make one unsupported
    resetAttribs();
    testAttribs->addXmlns(OUString::createFromAscii("w"), W_NS);
    testAttribs->addXmlns(OUString::createFromAscii("u"), UNSUPPORTED_NS);
    testAttribs->addRequires(OUString::createFromAscii("w u"));

    OUString requires2;
    std::vector<std::pair<OUString, OUString>> prefixMap2 =
        MceProcessor::extractNamespaceDeclarations(attribsRef, requires2);

    ASSERT_FALSE(MceProcessor::isChoiceEligible(requires2, prefixMap2))
        << "One unsupported namespace makes entire Choice ineligible";
}

// selectBranch: first eligible Choice wins
TEST_F(MceProcessorTest, FirstEligibleChoiceWins)
{
    std::vector<bool> eligible = { false, true, true, false };
    MceProcessor::Selection sel = MceProcessor::selectBranch(eligible, true);

    ASSERT_EQ(MceProcessor::BRANCH_CHOICE, sel.meResult);
    ASSERT_EQ(1, sel.mnChoiceIndex) << "Second Choice (index 1) is first eligible";
}

// selectBranch: no eligible Choice, has Fallback -> Fallback
TEST_F(MceProcessorTest, NoEligibleChoiceSelectsFallback)
{
    std::vector<bool> eligible = { false, false, false };
    MceProcessor::Selection sel = MceProcessor::selectBranch(eligible, true);

    ASSERT_EQ(MceProcessor::BRANCH_FALLBACK, sel.meResult);
    ASSERT_EQ(-1, sel.mnChoiceIndex);
}

// selectBranch: no eligible Choice, no Fallback -> NONE
TEST_F(MceProcessorTest, NoEligibleChoiceNoFallbackReturnsNone)
{
    std::vector<bool> eligible = { false, false };
    MceProcessor::Selection sel = MceProcessor::selectBranch(eligible, false);

    ASSERT_EQ(MceProcessor::BRANCH_NONE, sel.meResult);
    ASSERT_EQ(-1, sel.mnChoiceIndex);
}

// selectBranch: eligible Choice exists, Fallback present -> Choice wins
TEST_F(MceProcessorTest, EligibleChoiceOverridesFallback)
{
    std::vector<bool> eligible = { true };
    MceProcessor::Selection sel = MceProcessor::selectBranch(eligible, true);

    ASSERT_EQ(MceProcessor::BRANCH_CHOICE, sel.meResult);
    ASSERT_EQ(0, sel.mnChoiceIndex);
}

// extractNamespaceDeclarations: xmlns declarations
TEST_F(MceProcessorTest, ExtractNamespaceDeclarations)
{
    testAttribs->addXmlns(OUString(), W_NS);           // default namespace
    testAttribs->addXmlns(OUString::createFromAscii("w"), W_NS);
    testAttribs->addXmlns(OUString::createFromAscii("mc"), MC_NS);

    OUString requires;
    std::vector<std::pair<OUString, OUString>> prefixMap =
        MceProcessor::extractNamespaceDeclarations(attribsRef, requires);

    ASSERT_EQ(3u, prefixMap.size());

    bool foundDefault = false, foundW = false, foundMC = false;
    for (const auto& p : prefixMap)
    {
        if (p.first.getLength() == 0 && p.second == W_NS) foundDefault = true;
        if (p.first == OUString::createFromAscii("w") && p.second == W_NS) foundW = true;
        if (p.first == OUString::createFromAscii("mc") && p.second == MC_NS) foundMC = true;
    }
    ASSERT_TRUE(foundDefault) << "default xmlns";
    ASSERT_TRUE(foundW) << "xmlns:w";
    ASSERT_TRUE(foundMC) << "xmlns:mc";
}

// extractNamespaceDeclarations: extracts Requires
TEST_F(MceProcessorTest, ExtractRequiresAttribute)
{
    testAttribs->addXmlns(OUString::createFromAscii("w"), W_NS);
    testAttribs->addRequires(OUString::createFromAscii("w"));

    OUString requires;
    std::vector<std::pair<OUString, OUString>> prefixMap =
        MceProcessor::extractNamespaceDeclarations(attribsRef, requires);

    ASSERT_EQ(OUString::createFromAscii("w"), requires);
}

} // anonymous namespace