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


#ifndef OOX_QA_GTEST_MCE_RECORDING_DELEGATE_HXX
#define OOX_QA_GTEST_MCE_RECORDING_DELEGATE_HXX

#include <com/sun/star/xml/sax/XFastContextHandler.hpp>
#include <com/sun/star/xml/sax/XFastAttributeList.hpp>
#include <cppuhelper/implbase1.hxx>
#include <rtl/ustring.hxx>
#include <vector>
#include <string>

namespace oox { namespace qa { namespace gtest {

struct Event
{
    enum Type
    {
        StartFastElement,
        StartUnknownElement,
        EndFastElement,
        EndUnknownElement,
        Characters,
        CreateFastChildContext,
        CreateUnknownChildContext
    } type;

    sal_Int32 elementToken;
    ::rtl::OUString namespaceURI;
    ::rtl::OUString localName;
    ::rtl::OUString characters;
    ::com::sun::star::uno::Reference<
        ::com::sun::star::xml::sax::XFastAttributeList > attribs;
    ::com::sun::star::uno::Reference<
        ::com::sun::star::xml::sax::XFastContextHandler > returnedContext;

    Event(Type t) : type(t), elementToken(0) {}
    Event(Type t, sal_Int32 token) : type(t), elementToken(token) {}
    Event(Type t, const ::rtl::OUString& ns, const ::rtl::OUString& name)
        : type(t), elementToken(0), namespaceURI(ns), localName(name) {}
    Event(Type t, const ::rtl::OUString& chars)
        : type(t), elementToken(0), characters(chars) {}
};

// Child context that records events
class RecordingChildContext : public ::cppu::WeakImplHelper1<
    ::com::sun::star::xml::sax::XFastContextHandler >
{
public:
    RecordingChildContext(std::vector<Event>* pParentEvents)
        : mpParentEvents(pParentEvents) {}

    virtual void SAL_CALL startFastElement(
        ::sal_Int32 Element,
        const ::com::sun::star::uno::Reference<
            ::com::sun::star::xml::sax::XFastAttributeList >& Attribs ) override
    {
        if (mpParentEvents)
            mpParentEvents->emplace_back(Event::StartFastElement, Element);
    }

    virtual void SAL_CALL startUnknownElement(
        const ::rtl::OUString& Namespace,
        const ::rtl::OUString& Name,
        const ::com::sun::star::uno::Reference<
            ::com::sun::star::xml::sax::XFastAttributeList >& Attribs ) override
    {
        if (mpParentEvents)
            mpParentEvents->emplace_back(Event::StartUnknownElement, Namespace, Name);
    }

    virtual void SAL_CALL endFastElement( ::sal_Int32 Element ) override
    {
        if (mpParentEvents)
            mpParentEvents->emplace_back(Event::EndFastElement, Element);
    }

    virtual void SAL_CALL endUnknownElement(
        const ::rtl::OUString& Namespace,
        const ::rtl::OUString& Name ) override
    {
        if (mpParentEvents)
            mpParentEvents->emplace_back(Event::EndUnknownElement, Namespace, Name);
    }

    virtual ::com::sun::star::uno::Reference<
        ::com::sun::star::xml::sax::XFastContextHandler > SAL_CALL
    createFastChildContext(
        ::sal_Int32 Element,
        const ::com::sun::star::uno::Reference<
            ::com::sun::star::xml::sax::XFastAttributeList >& Attribs ) override
    {
        if (mpParentEvents)
            mpParentEvents->emplace_back(Event::CreateFastChildContext, Element);
        return new RecordingChildContext(mpParentEvents);
    }

    virtual ::com::sun::star::uno::Reference<
        ::com::sun::star::xml::sax::XFastContextHandler > SAL_CALL
    createUnknownChildContext(
        const ::rtl::OUString& Namespace,
        const ::rtl::OUString& Name,
        const ::com::sun::star::uno::Reference<
            ::com::sun::star::xml::sax::XFastAttributeList >& Attribs ) override
    {
        if (mpParentEvents)
            mpParentEvents->emplace_back(Event::CreateUnknownChildContext, Namespace, Name);
        return new RecordingChildContext(mpParentEvents);
    }

    virtual void SAL_CALL characters( const ::rtl::OUString& aChars ) override
    {
        if (mpParentEvents)
            mpParentEvents->emplace_back(Event::Characters, aChars);
    }

private:
    std::vector<Event>* mpParentEvents;
};

class RecordingDelegate : public ::cppu::WeakImplHelper1<
    ::com::sun::star::xml::sax::XFastContextHandler >
{
public:
    std::vector<Event> events;

    // XFastContextHandler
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

    // Note: WeakImplHelper1 handles acquire/release/queryInterface for the OWeakObject path.
    // For XFastContextHandler interface, we rely on queryInterface from XInterface.
    // The test should use UNO_QUERY pattern when creating References.

    void clear() { events.clear(); }

    // Assertion helpers
    void assertEventCount(size_t expected, const char* context) const;
    void assertEventSequence(const std::vector<Event::Type>& expected, const char* context) const;
    void assertNoEvents(const char* context) const;
    std::string eventTypeToString(Event::Type t) const;
    std::string eventToString(const Event& e) const;
};

} } } // namespace oox::qa::gtest

#endif // OOX_QA_GTEST_MCE_RECORDING_DELEGATE_HXX