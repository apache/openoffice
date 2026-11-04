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



// MARKER(update_precomp.py): autogen include statement, do not remove
#include "precompiled_i18npool.hxx"
#include <breakiterator_unicode.hxx>
#include <localedata.hxx>
#include <unicode/uchar.h>
#include <unicode/locid.h>
#include <unicode/rbbi.h>
#include <unicode/udata.h>
#include <unicode/ubrk.h>
#if (U_ICU_VERSION_MAJOR_NUM >= 56)
#include <unicode/filteredbrk.h>   // ICU 56+; absent on the WinXP axis (ICU 49)
#endif
#include <rtl/strbuf.hxx>
#include <rtl/ustring.hxx>

U_CDECL_BEGIN
extern const char OpenOffice_dat[];
U_CDECL_END

using namespace ::com::sun::star;
using namespace ::com::sun::star::lang;
using namespace ::rtl;

namespace com { namespace sun { namespace star { namespace i18n {

#define ERROR ::com::sun::star::uno::RuntimeException()

//#define ImplementName "com.sun.star.i18n.BreakIterator_Unicode";


BreakIterator_Unicode::BreakIterator_Unicode() :
    cBreakIterator( "com.sun.star.i18n.BreakIterator_Unicode" ),    // implementation name
    wordRule( "word" ),
    lineRule( "line" ),
    result(),
    character(),
    word(),
    sentence(),
    line(),
    icuBI( NULL ),
    aLocale(),
    aBreakType(),
    aWordType(),
    bDictDanglingDash(sal_False),
    bDictHungarian(sal_False)
{
}


BreakIterator_Unicode::~BreakIterator_Unicode()
{
        if (icuBI && icuBI->aBreakIterator) {
            delete icuBI->aBreakIterator;
            icuBI->aBreakIterator=NULL;
        }
        if (character.aBreakIterator) delete character.aBreakIterator;
        if (word.aBreakIterator) delete word.aBreakIterator;
        if (sentence.aBreakIterator) delete sentence.aBreakIterator;
        if (line.aBreakIterator) delete line.aBreakIterator;
}

// loading ICU breakiterator on demand.
void SAL_CALL BreakIterator_Unicode::loadICUBreakIterator(const com::sun::star::lang::Locale& rLocale,
        sal_Int16 rBreakType, sal_Int16 rWordType, const sal_Char *rule, const OUString& rText)
{
    sal_Bool newBreak = sal_False;
    UErrorCode status = U_ZERO_ERROR;
    switch (rBreakType) {
        case LOAD_CHARACTER_BREAKITERATOR: icuBI=&character; break;
        case LOAD_WORD_BREAKITERATOR:      icuBI=&word; break;
        case LOAD_SENTENCE_BREAKITERATOR:  icuBI=&sentence; break;
        case LOAD_LINE_BREAKITERATOR:      icuBI=&line; break;
    }
    if (!icuBI->aBreakIterator || rWordType != aWordType ||
            rLocale.Language != aLocale.Language || rLocale.Country != aLocale.Country ||
            rLocale.Variant != aLocale.Variant) {
        if (icuBI->aBreakIterator) {
            delete icuBI->aBreakIterator;
            icuBI->aBreakIterator=NULL;
        }
        icu::Locale icuLocale(
                OUStringToOString(rLocale.Language, RTL_TEXTENCODING_ASCII_US).getStr(),
                OUStringToOString(rLocale.Country, RTL_TEXTENCODING_ASCII_US).getStr(),
                OUStringToOString(rLocale.Variant, RTL_TEXTENCODING_ASCII_US).getStr());

        status = U_ZERO_ERROR;
        switch (rBreakType) {
            case LOAD_CHARACTER_BREAKITERATOR:
                icuBI->aBreakIterator = icu::BreakIterator::createCharacterInstance(icuLocale, status);
                break;
            case LOAD_WORD_BREAKITERATOR:
                // ICU 78 removed setBreakType and the UDataMemory rule-image
                // constructor, so AOO's custom edit/dict/count word rules can no
                // longer be loaded.  Use ICU's stock word iterator; where a
                // WordType needs something else, it is done on top of ICU's
                // boundaries (WORD_COUNT: rule status in getWordBoundary;
                // DICTIONARY_WORD: extendDictionaryWord).
                icuBI->aBreakIterator = icu::BreakIterator::createWordInstance(icuLocale, status);
                if (rWordType == WordType::DICTIONARY_WORD) {
                    // the per-locale differences of the former dict_word
                    // rules, see extendDictionaryWord
                    uno::Sequence< OUString > aRules = LocaleData().getBreakIteratorRules(rLocale);
                    bDictDanglingDash = rLocale.Language.equalsAscii("fi") ||
                        (aRules.getLength() > 1 &&
                         aRules[1].equalsAscii("dict_word_prepostdash"));
                    bDictHungarian = rLocale.Language.equalsAscii("hu");
                }
                break;
            case LOAD_SENTENCE_BREAKITERATOR:
            {
                icu::BreakIterator* pSent = icu::BreakIterator::createSentenceInstance(icuLocale, status);
#if (U_ICU_VERSION_MAJOR_NUM >= 56)
                // Suppress sentence breaks after locale-known abbreviations
                // ("Mr.", "etc."), which the stock iterator would otherwise treat
                // as sentence ends -- the job the old custom sentence rules did.
                // FilteredBreakIteratorBuilder is ICU 56+; the WinXP axis (ICU 49)
                // simply gets the unfiltered stock sentence iterator.
                if (U_SUCCESS(status) && pSent) {
                    UErrorCode fstatus = U_ZERO_ERROR;
                    icu::FilteredBreakIteratorBuilder* pBuilder =
                        icu::FilteredBreakIteratorBuilder::createInstance(icuLocale, fstatus);
                    if (U_SUCCESS(fstatus) && pBuilder) {
                        UErrorCode bstatus = U_ZERO_ERROR;
                        icu::BreakIterator* pFiltered = pBuilder->build(pSent, bstatus);
                        if (U_SUCCESS(bstatus) && pFiltered)
                            pSent = pFiltered;          // build() adopted pSent
                        else
                            // build() adopts (and may free) pSent on failure;
                            // do not reuse it -- recreate an unfiltered iterator.
                            pSent = icu::BreakIterator::createSentenceInstance(icuLocale, status);
                    }
                    delete pBuilder;
                }
#endif
                icuBI->aBreakIterator = pSent;
                break;
            }
            case LOAD_LINE_BREAKITERATOR:
                icuBI->aBreakIterator = icu::BreakIterator::createLineInstance(icuLocale, status);
                break;
        }
        if ( !U_SUCCESS(status) || !icuBI->aBreakIterator ) {
            icuBI->aBreakIterator=NULL;
            throw ERROR;
        }
        if (icuBI->aBreakIterator) {
            aLocale=rLocale;
            aWordType=rWordType;
            aBreakType=rBreakType;
            newBreak=sal_True;
        } else {
            throw ERROR;
        }
    }

    if (newBreak || icuBI->aICUText.compare(icu::UnicodeString(reinterpret_cast<const UChar *>(rText.getStr()), rText.getLength()))) {	// UChar != sal_Unicode in MinGW
        icuBI->aICUText=icu::UnicodeString(reinterpret_cast<const UChar *>(rText.getStr()), rText.getLength());
        icuBI->aBreakIterator->setText(icuBI->aICUText);
    }
}


sal_Int32 SAL_CALL BreakIterator_Unicode::nextCharacters( const OUString& Text,
        sal_Int32 nStartPos, const lang::Locale &rLocale,
        sal_Int16 nCharacterIteratorMode, sal_Int32 nCount, sal_Int32& nDone )
{
        if (nCharacterIteratorMode == CharacterIteratorMode::SKIPCELL ) { // for CELL mode
            loadICUBreakIterator(rLocale, LOAD_CHARACTER_BREAKITERATOR, 0, "char", Text);
            for (nDone = 0; nDone < nCount; nDone++) {
                nStartPos = character.aBreakIterator->following(nStartPos);
                if (nStartPos == icu::BreakIterator::DONE)
                    return Text.getLength();
            }
        } else { // for CHARACTER mode
            for (nDone = 0; nDone < nCount && nStartPos < Text.getLength(); nDone++)
                Text.iterateCodePoints(&nStartPos, 1);
        }
        return nStartPos;
}

sal_Int32 SAL_CALL BreakIterator_Unicode::previousCharacters( const OUString& Text,
        sal_Int32 nStartPos, const lang::Locale& rLocale,
        sal_Int16 nCharacterIteratorMode, sal_Int32 nCount, sal_Int32& nDone )
{
        if (nCharacterIteratorMode == CharacterIteratorMode::SKIPCELL ) { // for CELL mode
            loadICUBreakIterator(rLocale, LOAD_CHARACTER_BREAKITERATOR, 0, "char", Text);
            for (nDone = 0; nDone < nCount; nDone++) {
                nStartPos = character.aBreakIterator->preceding(nStartPos);
                if (nStartPos == icu::BreakIterator::DONE)
                    return 0;
            }
        } else { // for BS to delete one char and CHARACTER mode.
            for (nDone = 0; nDone < nCount && nStartPos > 0; nDone++)
                Text.iterateCodePoints(&nStartPos, -1);
        }
        return nStartPos;
}


// DICTIONARY_WORD is the unit spell checking and hyphenation hand to the
// dictionaries.  ICU's word segments split a few of those that dictionaries
// expect whole (and that AOO's former dict_word rules kept together), so they
// are rejoined here, on top of ICU's boundaries -- the same approach as the
// WORD_COUNT rule-status check:
//   - word pieces joined by '-', '@' or '.':   E-Mail, peter@example.com
//   - one trailing '.', for abbreviations:     usw.  z.B.
//   - a leading or trailing '-' (bDictDanglingDash) where the locale's
//     DictionaryMode is dict_word_prepostdash (de, nds, nl, sv), and for
//     Finnish (former dict_word_fi):   "Arbeits- und", "-nehmer", "kansa- ja"
//   - Hungarian (former dict_word_hu, bDictHungarian): suffixes on numbers and
//     symbols, and the en/em dash as a joiner:   5%-kal, §-ban, 50°-os,
//     100€-ért, Budapest–Bécs, 2–3
// Measured against AOO 4.1.17: Hebrew (gershayim, geresh, ASCII quote and
// apostrophe), Catalan (middle dot, elision) and the Finnish colon (EU:n) are
// already segmented by ICU itself exactly as the old rules did.
static inline bool lcl_isDictJoiner( sal_Unicode c, sal_Bool bHungarian )
{
    return c == '-' || c == '@' || c == '.' ||
           (bHungarian && (c == 0x2013 || c == 0x2014));    // en dash, em dash
}

// Hungarian: symbols a suffix attaches to (%, per mille, per ten thousand,
// section, degree, euro)
static inline bool lcl_isDictSymbol( sal_Unicode c, sal_Bool bHungarian )
{
    return bHungarian && (c == '%' || c == 0x2030 || c == 0x2031 ||
                          c == 0x00a7 || c == 0x00b0 || c == 0x20ac);
}

Boundary SAL_CALL BreakIterator_Unicode::extendDictionaryWord( const OUString& Text, Boundary aBoundary )
{
        icu::BreakIterator* bi = word.aBreakIterator;
        const sal_Unicode* p = Text.getStr();
        const sal_Int32 len = Text.getLength();
        const sal_Bool bHu = bDictHungarian;
        sal_Int32 s = aBoundary.startPos, e = aBoundary.endPos;
        if (s < 0 || e > len || s >= e)
            return aBoundary;

        #define IS_WORDCHAR(c) (u_isalnum(c) || lcl_isDictSymbol(c, bHu))

        if (!IS_WORDCHAR(p[s])) {
            if (e - s != 1 || s == 0 || !IS_WORDCHAR(p[s-1]))
                return aBoundary;
            if (p[s] == '.' && (e == len || !IS_WORDCHAR(p[e]))) {
                // the abbreviation dot of the word before it (the position
                // was right after "usw."): that word, the dot is re-added below
                e = s;
                s = lcl_isDictSymbol(p[s-1], bHu) ? s - 1 : bi->preceding(s);
            } else if (lcl_isDictJoiner(p[s], bHu) && e < len && IS_WORDCHAR(p[e])) {
                // a lone joiner between two word pieces (the position was on
                // the '-' of E-Mail): take the pieces on both sides
                s = lcl_isDictSymbol(p[s-1], bHu) ? s - 1 : bi->preceding(s);
                e = lcl_isDictSymbol(p[e], bHu) ? e + 1 : bi->following(e);
            } else
                return aBoundary;
            if (s == icu::BreakIterator::DONE || e == icu::BreakIterator::DONE)
                return aBoundary;
        }

        // grow to the right: a symbol, a word piece right after a symbol, or a
        // joiner followed by a word piece
        while (e < len) {
            sal_Int32 n = icu::BreakIterator::DONE;
            if (lcl_isDictSymbol(p[e], bHu))
                n = e + 1;
            else if (u_isalnum(p[e]) && lcl_isDictSymbol(p[e-1], bHu))
                n = bi->following(e);
            else if (e + 1 < len && lcl_isDictJoiner(p[e], bHu) && IS_WORDCHAR(p[e+1]))
                n = lcl_isDictSymbol(p[e+1], bHu) ? e + 2 : bi->following(e + 1);
            if (n == icu::BreakIterator::DONE || n <= e)
                break;
            e = n;
        }
        // and to the left, symmetrically
        while (s > 0) {
            sal_Int32 n = icu::BreakIterator::DONE;
            if (lcl_isDictSymbol(p[s-1], bHu))
                n = s - 1;
            else if (u_isalnum(p[s-1]) && lcl_isDictSymbol(p[s], bHu))
                n = bi->preceding(s);
            else if (s >= 2 && lcl_isDictJoiner(p[s-1], bHu) && IS_WORDCHAR(p[s-2]))
                n = lcl_isDictSymbol(p[s-2], bHu) ? s - 2 : bi->preceding(s - 1);
            if (n == icu::BreakIterator::DONE || n >= s)
                break;
            s = n;
        }

        #undef IS_WORDCHAR

        // abbreviation dot, or a dangling hyphen where the locale wants one
        if (e < len && p[e] == '.')
            ++e;
        else if (bDictDanglingDash && e < len && p[e] == '-' &&
                (e + 1 == len || !u_isalnum(p[e+1])))
            ++e;
        if (bDictDanglingDash && s > 0 && p[s-1] == '-' &&
                (s == 1 || !u_isalnum(p[s-2])))
            --s;

        aBoundary.startPos = s;
        aBoundary.endPos = e;
        return aBoundary;
}


Boundary SAL_CALL BreakIterator_Unicode::nextWord( const OUString& Text, sal_Int32 nStartPos,
    const lang::Locale& rLocale, sal_Int16 rWordType )
{
        loadICUBreakIterator(rLocale, LOAD_WORD_BREAKITERATOR, rWordType, NULL, Text);

        result.startPos = word.aBreakIterator->following(nStartPos);
        if( result.startPos >= Text.getLength() || result.startPos == icu::BreakIterator::DONE )
            result.endPos = result.startPos;
        else {
            if ( (rWordType == WordType::ANYWORD_IGNOREWHITESPACES ||
                    rWordType == WordType::DICTIONARY_WORD ) &&
                        u_isWhitespace(Text.iterateCodePoints(&result.startPos, 0)) )
                result.startPos = word.aBreakIterator->following(result.startPos);

            result.endPos = word.aBreakIterator->following(result.startPos);
            if(result.endPos == icu::BreakIterator::DONE)
                result.endPos = result.startPos;
        }
        if (rWordType == WordType::DICTIONARY_WORD && result.startPos < result.endPos) {
            Boundary aWord = extendDictionaryWord(Text, result);
            // nStartPos was inside (or at the start of) a joined word: there is
            // no word boundary inside it, so the next word comes after it
            if (aWord.startPos <= nStartPos)
                return nextWord(Text, aWord.endPos, rLocale, rWordType);
            result = aWord;
        }
        return result;
}


Boundary SAL_CALL BreakIterator_Unicode::previousWord(const OUString& Text, sal_Int32 nStartPos,
        const lang::Locale& rLocale, sal_Int16 rWordType)
{
        loadICUBreakIterator(rLocale, LOAD_WORD_BREAKITERATOR, rWordType, NULL, Text);

        result.startPos = word.aBreakIterator->preceding(nStartPos);
        if( result.startPos < 0 || result.startPos == icu::BreakIterator::DONE)
            result.endPos = result.startPos;
        else {
            if ( (rWordType == WordType::ANYWORD_IGNOREWHITESPACES ||
                    rWordType == WordType::DICTIONARY_WORD) &&
                        u_isWhitespace(Text.iterateCodePoints(&result.startPos, 0)) )
                result.startPos = word.aBreakIterator->preceding(result.startPos);

            result.endPos = word.aBreakIterator->following(result.startPos);
            if(result.endPos == icu::BreakIterator::DONE)
                result.endPos = result.startPos;
        }
        if (rWordType == WordType::DICTIONARY_WORD && result.startPos < result.endPos)
            result = extendDictionaryWord(Text, result);
        return result;
}


Boundary SAL_CALL BreakIterator_Unicode::getWordBoundary( const OUString& Text, sal_Int32 nPos, const lang::Locale& rLocale,
        sal_Int16 rWordType, sal_Bool bDirection )
{
        loadICUBreakIterator(rLocale, LOAD_WORD_BREAKITERATOR, rWordType, NULL, Text);
        sal_Int32 len = Text.getLength();

        // WORD_COUNT: return only the segments ICU classifies as real words
        // (word rule status >= UBRK_WORD_NONE_LIMIT), skipping punctuation and
        // space (the UBRK_WORD_NONE band).  This is ICU's own word-count idiom
        // and replaces AOO's former count_word rule, whose sole job was to keep
        // standalone punctuation from being counted.  Always scans forward.
        if (rWordType == WordType::WORD_COUNT) {
            icu::BreakIterator* bi = word.aBreakIterator;
            sal_Int32 start = bi->isBoundary(nPos) ? nPos : bi->preceding(nPos);
            if (start == icu::BreakIterator::DONE)
                start = 0;
            for (sal_Int32 end = bi->following(start);
                 end != icu::BreakIterator::DONE;
                 start = end, end = bi->following(start)) {
                // getRuleStatus() reflects the segment [start, end] just stepped over
                if (bi->getRuleStatus() >= UBRK_WORD_NONE_LIMIT) {
                    result.startPos = start;
                    result.endPos   = end;
                    return result;
                }
            }
            // no real word at or after nPos
            result.startPos = result.endPos = len;
            return result;
        }

        if(word.aBreakIterator->isBoundary(nPos)) {
            result.startPos = result.endPos = nPos;
            if((bDirection || nPos == 0) && nPos < len) //forward
                result.endPos = word.aBreakIterator->following(nPos);
            else
                result.startPos = word.aBreakIterator->preceding(nPos);
        } else {
            if(nPos <= 0) {
                result.startPos = 0;
                result.endPos = len ? word.aBreakIterator->following((sal_Int32)0) : 0;
            } else if(nPos >= len) {
                result.startPos = word.aBreakIterator->preceding(len);
                result.endPos = len;
            } else {
                result.startPos = word.aBreakIterator->preceding(nPos);
                result.endPos = word.aBreakIterator->following(nPos);
            }
        }
        if (result.startPos == icu::BreakIterator::DONE)
            result.startPos = result.endPos;
        else if (result.endPos == icu::BreakIterator::DONE)
            result.endPos = result.startPos;

        if (rWordType == WordType::DICTIONARY_WORD)
            result = extendDictionaryWord(Text, result);
        return result;
}


sal_Int32 SAL_CALL BreakIterator_Unicode::beginOfSentence( const OUString& Text, sal_Int32 nStartPos,
        const lang::Locale &rLocale )
{
        loadICUBreakIterator(rLocale, LOAD_SENTENCE_BREAKITERATOR, 0, "sent", Text);

        sal_Int32 len = Text.getLength();
        if (len > 0 && nStartPos == len)
            Text.iterateCodePoints(&nStartPos, -1); // issue #i27703# treat end position as part of last sentence
        if (!sentence.aBreakIterator->isBoundary(nStartPos))
            nStartPos = sentence.aBreakIterator->preceding(nStartPos);

        // skip preceding space.
        sal_uInt32 ch = Text.iterateCodePoints(&nStartPos, 1);
        while (nStartPos < len && u_isWhitespace(ch)) ch = Text.iterateCodePoints(&nStartPos, 1);
		Text.iterateCodePoints(&nStartPos, -1);

        return nStartPos;
}

sal_Int32 SAL_CALL BreakIterator_Unicode::endOfSentence( const OUString& Text, sal_Int32 nStartPos,
        const lang::Locale &rLocale )
{
        loadICUBreakIterator(rLocale, LOAD_SENTENCE_BREAKITERATOR, 0, "sent", Text);

        sal_Int32 len = Text.getLength();
        if (len > 0 && nStartPos == len)
            Text.iterateCodePoints(&nStartPos, -1); // issue #i27703# treat end position as part of last sentence
        nStartPos = sentence.aBreakIterator->following(nStartPos);

        sal_Int32 nPos=nStartPos;
        while (nPos > 0 && u_isWhitespace(Text.iterateCodePoints(&nPos, -1))) nStartPos=nPos;

        return nStartPos;
}

LineBreakResults SAL_CALL BreakIterator_Unicode::getLineBreak(
        const OUString& Text, sal_Int32 nStartPos,
        const lang::Locale& rLocale, sal_Int32 nMinBreakPos,
        const LineBreakHyphenationOptions& hOptions,
        const LineBreakUserOptions& /*rOptions*/ )
{
        LineBreakResults lbr;

        if (nStartPos >= Text.getLength()) {
            lbr.breakIndex = Text.getLength();
            lbr.breakType = BreakType::WORDBOUNDARY;
            return lbr;
        }

        loadICUBreakIterator(rLocale, LOAD_LINE_BREAKITERATOR, 0, lineRule, Text);

        sal_Bool GlueSpace=sal_True;
        while (GlueSpace) {
            if (line.aBreakIterator->preceding(nStartPos + 1) == nStartPos) { //Line boundary break
                lbr.breakIndex = nStartPos;
                lbr.breakType = BreakType::WORDBOUNDARY;
            } else if (hOptions.rHyphenator.is()) { //Hyphenation break
                Boundary wBoundary = getWordBoundary( Text, nStartPos, rLocale,
                                                WordType::DICTIONARY_WORD, false);
                uno::Reference< linguistic2::XHyphenatedWord > aHyphenatedWord;
                aHyphenatedWord = hOptions.rHyphenator->hyphenate(Text.copy(wBoundary.startPos,
                    wBoundary.endPos - wBoundary.startPos), rLocale,
                    (sal_Int16) (hOptions.hyphenIndex - wBoundary.startPos), hOptions.aHyphenationOptions);
                if (aHyphenatedWord.is()) {
                    lbr.rHyphenatedWord = aHyphenatedWord;
                    if(wBoundary.startPos + aHyphenatedWord->getHyphenationPos() + 1 < nMinBreakPos )
                        lbr.breakIndex = -1;
                    else
                        lbr.breakIndex = wBoundary.startPos; //aHyphenatedWord->getHyphenationPos();
                    lbr.breakType = BreakType::HYPHENATION;
                } else {
                    lbr.breakIndex = line.aBreakIterator->preceding(nStartPos);
                    lbr.breakType = BreakType::WORDBOUNDARY;
                }
            } else { //word boundary break
                lbr.breakIndex = line.aBreakIterator->preceding(nStartPos);
                lbr.breakType = BreakType::WORDBOUNDARY;
            }

#define WJ 0x2060   // Word Joiner
            GlueSpace=sal_False;
            if (lbr.breakType == BreakType::WORDBOUNDARY) {
                nStartPos = lbr.breakIndex;
                if (Text[nStartPos--] == WJ)
                    GlueSpace=sal_True;
                while (nStartPos >= 0 &&
                    (u_isWhitespace(Text.iterateCodePoints(&nStartPos, 0)) || Text[nStartPos] == WJ)) {
                    if (Text[nStartPos--] == WJ)
                        GlueSpace=sal_True;
                }
                if (GlueSpace && nStartPos < 0)  {
                    lbr.breakIndex = 0;
                    break;
                }
            }
        }

        return lbr;
}



OUString SAL_CALL
BreakIterator_Unicode::getImplementationName(void)
{
        return OUString::createFromAscii(cBreakIterator);
}

sal_Bool SAL_CALL
BreakIterator_Unicode::supportsService(const OUString& rServiceName)
{
        return !rServiceName.compareToAscii(cBreakIterator);
}

uno::Sequence< OUString > SAL_CALL
BreakIterator_Unicode::getSupportedServiceNames(void)
{
        uno::Sequence< OUString > aRet(1);
        aRet[0] = OUString::createFromAscii(cBreakIterator);
        return aRet;
}

} } } }
