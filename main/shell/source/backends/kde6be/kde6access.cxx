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

#include "precompiled_shell.hxx"
#include "sal/config.h"

#define QT_NO_KEYWORDS 1
#include "QDir"
#include "QFont"
#include "QFontDatabase"
#include "QStandardPaths"
#include "QString"
#include "QUrl"
#include "kconfig.h"
#include "kconfiggroup.h"
#include "ksharedconfig.h"

#include "com/sun/star/uno/Any.hxx"
#include "cppu/unotype.hxx"
#include "osl/diagnose.h"
#include "osl/file.h"
#include "rtl/string.h"
#include "rtl/ustring.hxx"

#include "kde6access.hxx"

#include <cstdlib>

#define SPACE      ' '
#define COMMA      ','
#define SEMI_COLON ';'

namespace kde6access {

namespace {

namespace css = com::sun::star;
namespace uno = css::uno;

rtl::OUString toOUString(const QString& rString)
{
    return rtl::OUString(
        reinterpret_cast<const sal_Unicode*>(rString.utf16()),
        rString.length());
}

// Proxy configuration, read directly from kioslaverc (the KF6
// KProtocolManager proxy getters used by the KDE4 backend do not
// exist anymore). ProxyType values as persisted by KDE's proxy
// configuration: 0=none, 1=manual, 2=PAC, 3=WPAD, 4=environment.
struct ProxyConfig
{
    int     m_nType;
    QUrl    m_aHttpProxy;
    QUrl    m_aHttpsProxy;
    QUrl    m_aFtpProxy;
    QString m_aNoProxyFor;

    ProxyConfig() : m_nType(0) {}
};

QUrl ParseProxyUrl(const QString& rValue)
{
    QString aValue = rValue.trimmed();
    if (aValue.isEmpty())
        return QUrl();
    if (!aValue.contains(QLatin1String("://")))
        aValue.prepend(QStringLiteral("http://"));
    return QUrl(aValue);
}

QString EnvProxyValue(const char* pLowerName, const char* pUpperName)
{
    const char* pValue = getenv(pLowerName);
    if (!pValue || !*pValue)
        pValue = getenv(pUpperName);
    return pValue ? QString::fromLocal8Bit(pValue) : QString();
}

ProxyConfig ReadProxyConfig()
{
    ProxyConfig aConfig;

    KSharedConfigPtr xConfig = KSharedConfig::openConfig(
        QStringLiteral("kioslaverc"));
    if (!xConfig.data())
        return aConfig;

    KConfigGroup aGroup(xConfig, "Proxy Settings");
    aConfig.m_nType = aGroup.readEntry(QStringLiteral("ProxyType"), 0);

    if (aConfig.m_nType == 1)
    {
        // ManualProxy: static per-protocol proxies from kioslaverc
        aConfig.m_aHttpProxy =
            ParseProxyUrl(aGroup.readEntry(QStringLiteral("httpProxy"), QString()));
        aConfig.m_aHttpsProxy =
            ParseProxyUrl(aGroup.readEntry(QStringLiteral("httpsProxy"), QString()));
        aConfig.m_aFtpProxy =
            ParseProxyUrl(aGroup.readEntry(QStringLiteral("ftpProxy"), QString()));
        aConfig.m_aNoProxyFor =
            aGroup.readEntry(QStringLiteral("NoProxyFor"), QString());
    }
    else if (aConfig.m_nType == 4)
    {
        // EnvVarProxy: values from the environment
        aConfig.m_aHttpProxy =
            ParseProxyUrl(EnvProxyValue("http_proxy", "HTTP_PROXY"));
        aConfig.m_aHttpsProxy =
            ParseProxyUrl(EnvProxyValue("https_proxy", "HTTPS_PROXY"));
        aConfig.m_aFtpProxy =
            ParseProxyUrl(EnvProxyValue("ftp_proxy", "FTP_PROXY"));
        aConfig.m_aNoProxyFor =
            EnvProxyValue("no_proxy", "NO_PROXY");
    }
    // PAC (2) and WPAD (3): the proxy address is determined
    // dynamically and cannot be reported statically (the KDE4
    // backend resolved it via KProtocolManager::proxyForUrl(),
    // which KF6 no longer provides); ooInetProxyType still
    // reports "proxy enabled" for these modes.

    return aConfig;
}

QUrl ProxyForProtocol(const ProxyConfig& rConfig, sal_Int32 nProtocol)
{
    // nProtocol: 0=FTP, 1=HTTP, 2=HTTPS
    switch (nProtocol)
    {
        case 0: return rConfig.m_aFtpProxy;
        case 1: return rConfig.m_aHttpProxy;
        default: return rConfig.m_aHttpsProxy;
    }
}

QFont ReadFixedFont()
{
    KSharedConfigPtr xConfig = KSharedConfig::openConfig(
        QStringLiteral("kdeglobals"));
    if (xConfig.data())
    {
        KConfigGroup aGroup(xConfig, "General");
        const QFont aFont = aGroup.readEntry(
            QStringLiteral("fixed"), QFont());
        if (!aFont.family().isEmpty())
            return aFont;
    }
    return QFontDatabase::systemFont(QFontDatabase::FixedFont);
}

QString ReadMailClientProgram()
{
    // KEMailSettings (KMime) is not available in this KF6 setup;
    // read the same configuration sources it consults: the
    // emaildefaults profile first, then kdeglobals [General].
    KSharedConfigPtr xDefaults = KSharedConfig::openConfig(
        QStringLiteral("emaildefaults"));
    if (xDefaults.data())
    {
        KConfigGroup aGroup(xDefaults, "Profiles/Default");
        const QString aClient = aGroup.readEntry(
            QStringLiteral("EmailClient"), QString());
        if (!aClient.isEmpty())
            return aClient.section(QLatin1Char(SPACE), 0, 0);
    }

    KSharedConfigPtr xConfig = KSharedConfig::openConfig(
        QStringLiteral("kdeglobals"));
    if (xConfig.data())
    {
        KConfigGroup aGroup(xConfig, "General");
        const QString aClient = aGroup.readEntry(
            QStringLiteral("EmailClient"), QString());
        if (!aClient.isEmpty())
            return aClient.section(QLatin1Char(SPACE), 0, 0);
    }

    return QStringLiteral("kmail");
}

} // anonymous namespace

css::beans::Optional<css::uno::Any> getValue(rtl::OUString const& id)
{
    if (id.equalsAsciiL(RTL_CONSTASCII_STRINGPARAM("ExternalMailer")))
    {
        return css::beans::Optional<css::uno::Any>(
            true, uno::makeAny(toOUString(ReadMailClientProgram())));
    }
    else if (id.equalsAsciiL(
                   RTL_CONSTASCII_STRINGPARAM("SourceViewFontHeight")))
    {
        const QFont aFixedFont = ReadFixedFont();
        short nFontHeight = static_cast<short>(
            aFixedFont.pointSize() > 0
                ? aFixedFont.pointSize() : aFixedFont.pixelSize());
        return css::beans::Optional<css::uno::Any>(
            true, uno::makeAny(nFontHeight));
    }
    else if (id.equalsAsciiL(
                   RTL_CONSTASCII_STRINGPARAM("SourceViewFontName")))
    {
        return css::beans::Optional<css::uno::Any>(
            true, uno::makeAny(toOUString(ReadFixedFont().family())));
    }
    else if (id.equalsAsciiL(
                   RTL_CONSTASCII_STRINGPARAM("EnableATToolSupport")))
    {
        // does not make much sense without an accessibility bridge
        return css::beans::Optional<css::uno::Any>(
            true, uno::makeAny(rtl::OUString::valueOf(sal_False)));
    }
    else if (id.equalsAsciiL(
                   RTL_CONSTASCII_STRINGPARAM("WorkPathVariable")))
    {
        QString aDocumentsDir(
            QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation));
        if (aDocumentsDir.isEmpty())
            aDocumentsDir = QDir::homePath();
        if (aDocumentsDir.endsWith(QLatin1Char('/')))
            aDocumentsDir.truncate(aDocumentsDir.length() - 1);
        rtl::OUString sDocumentsURL;
        osl_getFileURLFromSystemPath(
            toOUString(aDocumentsDir).pData, &sDocumentsURL.pData);
        return css::beans::Optional<css::uno::Any>(
            true, uno::makeAny(sDocumentsURL));
    }
    else if (id.equalsAsciiL(
                   RTL_CONSTASCII_STRINGPARAM("ooInetFTPProxyName")) ||
             id.equalsAsciiL(
                   RTL_CONSTASCII_STRINGPARAM("ooInetFTPProxyPort")) ||
             id.equalsAsciiL(
                   RTL_CONSTASCII_STRINGPARAM("ooInetHTTPProxyName")) ||
             id.equalsAsciiL(
                   RTL_CONSTASCII_STRINGPARAM("ooInetHTTPProxyPort")) ||
             id.equalsAsciiL(
                   RTL_CONSTASCII_STRINGPARAM("ooInetHTTPSProxyName")) ||
             id.equalsAsciiL(
                   RTL_CONSTASCII_STRINGPARAM("ooInetHTTPSProxyPort")))
    {
        const bool bFtp = id.equalsAsciiL(
            RTL_CONSTASCII_STRINGPARAM("ooInetFTPProxyName")) ||
            id.equalsAsciiL(
            RTL_CONSTASCII_STRINGPARAM("ooInetFTPProxyPort"));
        const bool bHttps = id.equalsAsciiL(
            RTL_CONSTASCII_STRINGPARAM("ooInetHTTPSProxyName")) ||
            id.equalsAsciiL(
            RTL_CONSTASCII_STRINGPARAM("ooInetHTTPSProxyPort"));
        const bool bPort = id.getLength() >= 4 &&
            id.copy(id.getLength() - 4).equalsAsciiL(
                RTL_CONSTASCII_STRINGPARAM("Port"));

        const ProxyConfig aProxyConfig = ReadProxyConfig();
        const QUrl aProxy = ProxyForProtocol(
            aProxyConfig, bFtp ? 0 : (bHttps ? 2 : 1));
        if (!aProxy.host().isEmpty() || !aProxy.toString().isEmpty())
        {
            if (bPort)
            {
                return css::beans::Optional<css::uno::Any>(
                    true, uno::makeAny(static_cast<sal_Int32>(aProxy.port())));
            }
            return css::beans::Optional<css::uno::Any>(
                true, uno::makeAny(toOUString(aProxy.host())));
        }
    }
    else if (id.equalsAsciiL(RTL_CONSTASCII_STRINGPARAM("ooInetNoProxy")))
    {
        const ProxyConfig aProxyConfig = ReadProxyConfig();
        if (aProxyConfig.m_nType != 0 &&
            !aProxyConfig.m_aNoProxyFor.isEmpty())
        {
            QString aNoProxyFor = aProxyConfig.m_aNoProxyFor;
            aNoProxyFor.replace(QLatin1Char(COMMA), QLatin1Char(SEMI_COLON));
            return css::beans::Optional<css::uno::Any>(
                true, uno::makeAny(toOUString(aNoProxyFor)));
        }
    }
    else if (id.equalsAsciiL(RTL_CONSTASCII_STRINGPARAM("ooInetProxyType")))
    {
        const ProxyConfig aProxyConfig = ReadProxyConfig();
        const sal_Int32 nProxyType = aProxyConfig.m_nType != 0 ? 1 : 0;
        return css::beans::Optional<css::uno::Any>(
            true, uno::makeAny(nProxyType));
    }
    else
    {
        OSL_ASSERT(false); // this cannot happen
    }
    return css::beans::Optional<css::uno::Any>();
}

} // namespace kde6access
