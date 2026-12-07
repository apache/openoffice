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


#ifndef OOX_QA_GTEST_MCE_TEST_ATTRIBUTES_HXX
#define OOX_QA_GTEST_MCE_TEST_ATTRIBUTES_HXX

#include <sax/fastattribs.hxx>
#include <com/sun/star/xml/sax/XFastAttributeList.hpp>
#include <rtl/ustring.hxx>
#include <rtl/string.hxx>

namespace oox { namespace qa { namespace gtest {

/**
 * Wrapper around sax_fastparser::FastAttributeList for test purposes.
 * Uses the production implementation which is known to work.
 */
class TestFastAttributeList
{
public:
    TestFastAttributeList()
        : mxFastAttrList(new sax_fastparser::FastAttributeList(nullptr))
    {
    }

    ~TestFastAttributeList()
    {
    }

    // Get the UNO reference for passing to production code
    ::com::sun::star::uno::Reference<
        ::com::sun::star::xml::sax::XFastAttributeList > getReference()
    {
        return ::com::sun::star::uno::Reference<
            ::com::sun::star::xml::sax::XFastAttributeList >(mxFastAttrList.get());
    }

    void addXmlns(const ::rtl::OUString& prefix, const ::rtl::OUString& uri)
    {
        if (prefix.getLength() == 0)
        {
            // Default namespace: xmlns="uri"
            mxFastAttrList->addUnknown(
                ::rtl::OUString(),  // empty namespace URL
                ::rtl::OUStringToOString(::rtl::OUString::createFromAscii("xmlns"), RTL_TEXTENCODING_UTF8),
                ::rtl::OUStringToOString(uri, RTL_TEXTENCODING_UTF8));
        }
        else
        {
            // Prefixed namespace: xmlns:prefix="uri"
            mxFastAttrList->addUnknown(
                ::rtl::OUString(),  // empty namespace URL
                ::rtl::OUStringToOString(::rtl::OUString::createFromAscii("xmlns:").concat(prefix), RTL_TEXTENCODING_UTF8),
                ::rtl::OUStringToOString(uri, RTL_TEXTENCODING_UTF8));
        }
    }

    void addRequires(const ::rtl::OUString& requires_)
    {
        mxFastAttrList->addUnknown(
            ::rtl::OUStringToOString(::rtl::OUString::createFromAscii("Requires"), RTL_TEXTENCODING_UTF8),
            ::rtl::OUStringToOString(requires_, RTL_TEXTENCODING_UTF8));
    }

    void clear()
    {
        mxFastAttrList->clear();
    }

private:
    ::com::sun::star::uno::Reference< sax_fastparser::FastAttributeList > mxFastAttrList;
};

} } } // namespace oox::qa::gtest

#endif // OOX_QA_GTEST_MCE_TEST_ATTRIBUTES_HXX