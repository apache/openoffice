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


#include "mce_recording_delegate.hxx"

#include <gtest/gtest.h>
#include <sstream>
#include <cassert>

namespace oox { namespace qa { namespace gtest {

using namespace ::com::sun::star::uno;
using namespace ::com::sun::star::xml::sax;
using ::rtl::OUString;

void RecordingDelegate::startFastElement(
    sal_Int32 Element,
    const Reference<XFastAttributeList>& Attribs )
{
    Event e(Event::StartFastElement, Element);
    e.attribs = Attribs;
    events.push_back(e);
}

void RecordingDelegate::startUnknownElement(
    const OUString& Namespace,
    const OUString& Name,
    const Reference<XFastAttributeList>& Attribs )
{
    Event e(Event::StartUnknownElement, Namespace, Name);
    e.attribs = Attribs;
    events.push_back(e);
}

void RecordingDelegate::endFastElement( sal_Int32 Element )
{
    events.emplace_back(Event::EndFastElement, Element);
}

void RecordingDelegate::endUnknownElement(
    const OUString& Namespace,
    const OUString& Name )
{
    events.emplace_back(Event::EndUnknownElement, Namespace, Name);
}

Reference<XFastContextHandler> RecordingDelegate::createFastChildContext(
    sal_Int32 Element,
    const Reference<XFastAttributeList>& Attribs )
{
    Event e(Event::CreateFastChildContext, Element);
    e.attribs = Attribs;
    events.push_back(e);
    return new RecordingChildContext(&events);
}

Reference<XFastContextHandler> RecordingDelegate::createUnknownChildContext(
    const OUString& Namespace,
    const OUString& Name,
    const Reference<XFastAttributeList>& Attribs )
{
    Event e(Event::CreateUnknownChildContext, Namespace, Name);
    e.attribs = Attribs;
    events.push_back(e);
    return new RecordingChildContext(&events);
}

void RecordingDelegate::characters( const OUString& aChars )
{
    events.emplace_back(Event::Characters, aChars);
}

void RecordingDelegate::assertEventCount(size_t expected, const char* context) const
{
    ASSERT_EQ(expected, events.size()) << context << ": expected " << expected << " events, got " << events.size();
}

void RecordingDelegate::assertEventSequence(const std::vector<Event::Type>& expected, const char* context) const
{
    ASSERT_EQ(expected.size(), events.size()) << context << ": sequence length mismatch";

    for (size_t i = 0; i < expected.size(); ++i)
    {
        ASSERT_EQ(expected[i], events[i].type) << context << ": event " << i
            << " expected " << eventTypeToString(expected[i])
            << " but got " << eventToString(events[i]);
    }
}

void RecordingDelegate::assertNoEvents(const char* context) const
{
    ASSERT_TRUE(events.empty()) << context << ": expected no events, got " << events.size();
}

std::string RecordingDelegate::eventTypeToString(Event::Type t) const
{
    switch (t)
    {
        case Event::StartFastElement: return "StartFastElement";
        case Event::StartUnknownElement: return "StartUnknownElement";
        case Event::EndFastElement: return "EndFastElement";
        case Event::EndUnknownElement: return "EndUnknownElement";
        case Event::Characters: return "Characters";
        case Event::CreateFastChildContext: return "CreateFastChildContext";
        case Event::CreateUnknownChildContext: return "CreateUnknownChildContext";
        default: return "Unknown";
    }
}

std::string RecordingDelegate::eventToString(const Event& e) const
{
    std::ostringstream oss;
    oss << eventTypeToString(e.type);
    if (e.elementToken != 0)
        oss << "(token=" << e.elementToken << ")";
    if (e.namespaceURI.getLength() > 0)
        oss << "(ns=" << OUStringToOString(e.namespaceURI, RTL_TEXTENCODING_UTF8).getStr() << ")";
    if (e.localName.getLength() > 0)
        oss << "(name=" << OUStringToOString(e.localName, RTL_TEXTENCODING_UTF8).getStr() << ")";
    if (e.characters.getLength() > 0)
        oss << "(chars=" << OUStringToOString(e.characters, RTL_TEXTENCODING_UTF8).getStr() << ")";
    return oss.str();
}

} } } // namespace oox::qa::gtest