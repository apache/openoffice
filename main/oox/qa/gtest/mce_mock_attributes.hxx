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


#ifndef OOX_QA_GTEST_MCE_MOCK_ATTRIBUTES_HXX
#define OOX_QA_GTEST_MCE_MOCK_ATTRIBUTES_HXX

#include <com/sun/star/xml/sax/XFastAttributeList.hpp>
#include <com/sun/star/xml/Attribute.hpp>
#include <com/sun/star/xml/FastAttribute.hpp>
#include <com/sun/star/xml/sax/FastToken.hpp>
#include <com/sun/star/lang/XTypeProvider.hpp>
#include <com/sun/star/uno/XWeak.hpp>
#include <com/sun/star/uno/XInterface.hpp>
#include <cppuhelper/implbase1.hxx>
#include <rtl/ustring.hxx>
#include <rtl/uuid.h>
#include <vector>
#include <string>

namespace oox { namespace qa { namespace gtest {

/** Mock implementation of XFastAttributeList for testing.
    Uses WeakImplHelper1 to properly implement UNO interfaces. */
class MockFastAttributeList : public ::cppu::WeakImplHelper1<
    ::com::sun::star::xml::sax::XFastAttributeList >
{
public:
    struct Attr
    {
        ::rtl::OUString name;
        ::rtl::OUString value;
        Attr(const ::rtl::OUString& n, const ::rtl::OUString& v) : name(n), value(v) {}
    };

    std::vector<Attr> attrs;

    void add(const ::rtl::OUString& name, const ::rtl::OUString& value)
    {
        attrs.emplace_back(name, value);
    }

    void addXmlns(const ::rtl::OUString& prefix, const ::rtl::OUString& uri)
    {
        ::rtl::OUString name = prefix.getLength() == 0
            ? ::rtl::OUString::createFromAscii("xmlns")
            : ::rtl::OUString::createFromAscii("xmlns:").concat(prefix);
        add(name, uri);
    }

    void addRequires(const ::rtl::OUString& requires_)
    {
        add(::rtl::OUString::createFromAscii("Requires"), requires_);
    }

    // XFastAttributeList - exact interface methods (token-based)
    virtual ::sal_Bool SAL_CALL hasAttribute( ::sal_Int32 /*Token*/ ) override
    {
        return false;
    }

    virtual ::sal_Int32 SAL_CALL getValueToken( ::sal_Int32 /*Token*/ ) override
    {
        return 0;
    }

    virtual ::sal_Int32 SAL_CALL getOptionalValueToken( ::sal_Int32 /*Token*/, ::sal_Int32 Default ) override
    {
        return Default;
    }

    virtual ::rtl::OUString SAL_CALL getValue( ::sal_Int32 /*Token*/ ) override
    {
        return ::rtl::OUString();
    }

    virtual ::rtl::OUString SAL_CALL getOptionalValue( ::sal_Int32 /*Token*/ ) override
    {
        return ::rtl::OUString();
    }

    virtual ::com::sun::star::uno::Sequence< ::com::sun::star::xml::Attribute >
    SAL_CALL getUnknownAttributes() override
    {
        ::com::sun::star::uno::Sequence< ::com::sun::star::xml::Attribute > seq(attrs.size());
        ::com::sun::star::xml::Attribute* pArray = seq.getArray();
        for (size_t i = 0; i < attrs.size(); ++i)
        {
            pArray[i].Name = attrs[i].name;
            pArray[i].Value = attrs[i].value;
        }
        return seq;
    }

    virtual ::com::sun::star::uno::Sequence< ::com::sun::star::xml::FastAttribute >
    SAL_CALL getFastAttributes() override
    {
        return ::com::sun::star::uno::Sequence< ::com::sun::star::xml::FastAttribute >();
    }

    // Additional helper methods (name-based, not in interface)
    ::sal_Int32 getLength()
    {
        return static_cast<sal_Int32>(attrs.size());
    }

    ::rtl::OUString getNameByIndex( ::sal_Int32 index )
    {
        if (index >= 0 && index < static_cast<sal_Int32>(attrs.size()))
            return attrs[static_cast<size_t>(index)].name;
        return ::rtl::OUString();
    }

    ::rtl::OUString getValueByIndex( ::sal_Int32 index )
    {
        if (index >= 0 && index < static_cast<sal_Int32>(attrs.size()))
            return attrs[static_cast<size_t>(index)].value;
        return ::rtl::OUString();
    }

    ::rtl::OUString getValueByName( const ::rtl::OUString& name )
    {
        for (const auto& a : attrs)
        {
            if (a.name == name)
                return a.value;
        }
        return ::rtl::OUString();
    }

    ::sal_Int32 getOptionalValueByName( const ::rtl::OUString& name,
                                         ::sal_Int32 defaultValue )
    {
        ::rtl::OUString v = getValueByName(name);
        if (v.getLength() > 0)
            return v.toInt32();
        return defaultValue;
    }

    ::rtl::OUString getOptionalValueByName( const ::rtl::OUString& name,
                                             const ::rtl::OUString& defaultValue )
    {
        ::rtl::OUString v = getValueByName(name);
        if (v.getLength() > 0)
            return v;
        return defaultValue;
    }

    ::sal_Int32 getFastToken(
        const ::rtl::OUString& /*Namespace*/,
        const ::rtl::OUString& /*Name*/ )
    {
        return ::com::sun::star::xml::sax::FastToken::DONTKNOW;
    }

    ::rtl::OUString getValueByFastToken(
        ::sal_Int32 /*Token*/ )
    {
        return ::rtl::OUString();
    }

    // Note: WeakImplHelper1 handles acquire/release/queryInterface for the OWeakObject path.
    // For XFastAttributeList interface, we rely on queryInterface from XInterface.
    // The test should use UNO_QUERY pattern when creating References.

    virtual ::com::sun::star::uno::Sequence< ::com::sun::star::uno::Type > SAL_CALL getTypes() override
    {
        ::com::sun::star::uno::Sequence< ::com::sun::star::uno::Type > aTypes( 2 );
        ::com::sun::star::uno::Type* pTypes = aTypes.getArray();
        pTypes[ 0 ] = ::cppu::UnoType< ::com::sun::star::xml::sax::XFastAttributeList >::get();
        pTypes[ 1 ] = ::cppu::UnoType< ::com::sun::star::lang::XTypeProvider >::get();
        return aTypes;
    }

    virtual ::com::sun::star::uno::Sequence< sal_Int8 > SAL_CALL getImplementationId() override
    {
        static ::com::sun::star::uno::Sequence< sal_Int8 > aId;
        if ( aId.getLength() == 0 )
        {
            aId.realloc( 16 );
            ::rtl_createUuid( (sal_uInt8*)aId.getArray(), 0, sal_True );
        }
        return aId;
    }

    virtual ~MockFastAttributeList() {}
};

} } } // namespace oox::qa::gtest

#endif // OOX_QA_GTEST_MCE_MOCK_ATTRIBUTES_HXX