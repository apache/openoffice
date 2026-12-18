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
#include "precompiled_vcl.hxx"

#include <gcach_ftyp.hxx>
#include <sallayout.hxx>
#include <salgdi.hxx>

#include <vcl/svapp.hxx>

#if OSL_DEBUG_LEVEL > 1
#include <cstdio>
#endif
#include <rtl/instance.hxx>

#include <harfbuzz/hb.h>
#include <unicode/uchar.h>
#include <unicode/uscript.h>
#include <unicode/utf16.h>

#include <vector>

namespace { struct SimpleLayoutEngine : public rtl::Static< ServerFontLayoutEngine, SimpleLayoutEngine > {}; }

// =======================================================================
// layout implementation for ServerFont
// =======================================================================

ServerFontLayout::ServerFontLayout( ServerFont& rFont )
:   mrServerFont( rFont )
{}

void ServerFontLayout::DrawText( SalGraphics& rSalGraphics ) const
{
    rSalGraphics.DrawServerFontLayout( *this );
}

// -----------------------------------------------------------------------

bool ServerFontLayout::LayoutText( ImplLayoutArgs& rArgs )
{
    ServerFontLayoutEngine* pLE = NULL;
    if( !(rArgs.mnFlags & SAL_LAYOUT_COMPLEX_DISABLED) )
        pLE = mrServerFont.GetLayoutEngine();
    if( !pLE )
        pLE = &SimpleLayoutEngine::get();

    bool bRet = (*pLE)( *this, rArgs );
    return bRet;
}

// -----------------------------------------------------------------------

void ServerFontLayout::AdjustLayout( ImplLayoutArgs& rArgs )
{
    GenericSalLayout::AdjustLayout( rArgs );

    // apply asian kerning if the glyphs are not already formatted
    if( (rArgs.mnFlags & SAL_LAYOUT_KERNING_ASIAN)
    && !(rArgs.mnFlags & SAL_LAYOUT_VERTICAL) )
        if( (rArgs.mpDXArray != NULL) || (rArgs.mnLayoutWidth != 0) )
            ApplyAsianKerning( rArgs.mpStr, rArgs.mnLength );

    // insert kashidas where requested by the formatting array
    if( (rArgs.mnFlags & SAL_LAYOUT_KASHIDA_JUSTIFICATON) && rArgs.mpDXArray )
    {
        int nKashidaIndex = mrServerFont.GetGlyphIndex( 0x0640 );
        if( nKashidaIndex != 0 )
        {
            const GlyphMetric& rGM = mrServerFont.GetGlyphMetric( nKashidaIndex );
            KashidaJustify( nKashidaIndex, rGM.GetCharWidth() );
            // TODO: kashida-GSUB/GPOS
        }
    }
}

// =======================================================================

bool ServerFontLayoutEngine::operator()( ServerFontLayout& rLayout, ImplLayoutArgs& rArgs )
{
    FreetypeServerFont& rFont = static_cast<FreetypeServerFont&>(rLayout.GetServerFont());

    Point aNewPos( 0, 0 );
    sal_GlyphId nOldGlyphId( GF_DROPPED);
    int nGlyphWidth = 0;
    GlyphItem aPrevItem;
    bool bRightToLeft;
    for( int nCharPos = -1; rArgs.GetNextPos( &nCharPos, &bRightToLeft ); )
    {
        sal_UCS4 cChar = rArgs.mpStr[ nCharPos ];
        if( (cChar >= 0xD800) && (cChar <= 0xDFFF) )
        {
            if( cChar >= 0xDC00 ) // this part of a surrogate pair was already processed
                continue;
            cChar = 0x10000 + ((cChar - 0xD800) << 10)
                  + (rArgs.mpStr[ nCharPos+1 ] - 0xDC00);
        }

        if( bRightToLeft )
            cChar = GetMirroredChar( cChar );
        sal_GlyphId aGlyphId = rFont.GetGlyphIndex( cChar );
        // when glyph fallback is needed update LayoutArgs
        if( !aGlyphId ) {
            rArgs.NeedFallback( nCharPos, bRightToLeft );
	    if( cChar >= 0x10000 ) // handle surrogate pairs
                rArgs.NeedFallback( nCharPos+1, bRightToLeft );
	}

        // apply pair kerning to prev glyph if requested
        if( SAL_LAYOUT_KERNING_PAIRS & rArgs.mnFlags )
        {
            int nKernValue = rFont.GetGlyphKernValue( nOldGlyphId, aGlyphId );
            nGlyphWidth += nKernValue;
            aPrevItem.mnNewWidth = nGlyphWidth;
        }

        // finish previous glyph
        if( nOldGlyphId != GF_DROPPED )
            rLayout.AppendGlyph( aPrevItem );
        aNewPos.X() += nGlyphWidth;

        // prepare GlyphItem for appending it in next round
        nOldGlyphId = aGlyphId;
        const GlyphMetric& rGM = rFont.GetGlyphMetric( aGlyphId );
        nGlyphWidth = rGM.GetCharWidth();
        int nGlyphFlags = bRightToLeft ? GlyphItem::IS_RTL_GLYPH : 0;
        aPrevItem = GlyphItem( nCharPos, aGlyphId, aNewPos, nGlyphFlags, nGlyphWidth );
    }

    // append last glyph item if any
    if( nOldGlyphId != GF_DROPPED )
        rLayout.AppendGlyph( aPrevItem );

    return true;
}

// =======================================================================
// bridge to HarfBuzz
// =======================================================================

static const hb_codepoint_t DELETED_GLYPH = 0xFFFF;

// HarfBuzz units per pixel
static const int HB_UNITS = 4096;

// off by default in HarfBuzz, but Arabic text always had them here
static const hb_feature_t aArabicFeatures[] =
{
    { HB_TAG('d','l','i','g'), 1, HB_FEATURE_GLOBAL_START, HB_FEATURE_GLOBAL_END },
    { HB_TAG('c','s','w','h'), 1, HB_FEATURE_GLOBAL_START, HB_FEATURE_GLOBAL_END }
};

// -----------------------------------------------------------------------

static hb_blob_t* hbGetTable( hb_face_t*, hb_tag_t nTag, void* pFont )
{
    char pTagName[5];
    hb_tag_to_string( nTag, pTagName );
    pTagName[4] = 0;

    // GetTable() can set a length and still return NULL
    sal_uLong nLength = 0;
    const unsigned char* pBuffer = static_cast<FreetypeServerFont*>(pFont)->GetTable( pTagName, &nLength );
    if( !pBuffer )
        return NULL;
    return hb_blob_create( reinterpret_cast<const char*>(pBuffer), nLength, HB_MEMORY_MODE_READONLY, NULL, NULL );
}

// -----------------------------------------------------------------------

static hb_bool_t hbGetGlyph( hb_font_t*, void* pFont, hb_codepoint_t nChar, hb_codepoint_t* pGlyph, void* )
{
    *pGlyph = static_cast<FreetypeServerFont*>(pFont)->GetRawGlyphIndex( nChar );
    // a font without joiners must not cause glyph fallback
    if( !*pGlyph && ((nChar == 0x200C) || (nChar == 0x200D)) )
        *pGlyph = DELETED_GLYPH;
    return (*pGlyph != 0);
}

// -----------------------------------------------------------------------

static hb_position_t hbGetAdvance( hb_font_t*, void* pFont, hb_codepoint_t nGlyph, void* )
{
    if( nGlyph == DELETED_GLYPH )
        return 0;
    return static_cast<FreetypeServerFont*>(pFont)->GetGlyphMetric( nGlyph ).GetCharWidth() * HB_UNITS;
}

// =======================================================================

class HbLayoutEngine : public ServerFontLayoutEngine
{
private:
    hb_font_t*              mpHbFont;
    hb_buffer_t*            mpHbBuffer;
    int                     meScriptCode;

                            HbLayoutEngine( const HbLayoutEngine& );
    HbLayoutEngine&         operator=( const HbLayoutEngine& );

public:
                            HbLayoutEngine( FreetypeServerFont& );
    virtual                 ~HbLayoutEngine();

    virtual bool            operator()( ServerFontLayout&, ImplLayoutArgs& );
};

// -----------------------------------------------------------------------

HbLayoutEngine::HbLayoutEngine( FreetypeServerFont& rServerFont )
:   mpHbFont( NULL ),
    mpHbBuffer( hb_buffer_create() ),
    meScriptCode( USCRIPT_INVALID_CODE )
{
    hb_face_t* pHbFace = hb_face_create_for_tables( hbGetTable, &rServerFont, NULL );
    hb_face_set_upem( pHbFace, rServerFont.GetEmUnits() );
    // HarfBuzz's own functions stay in the parent: mark fallback positioning needs its glyph extents
    hb_font_t* pHbParent = hb_font_create( pHbFace );
    hb_face_destroy( pHbFace );

    const ImplFontSelectData& rFSD = rServerFont.GetFontSelData();
    const int nXPixels = rFSD.mnWidth ? rFSD.mnWidth : rFSD.mnHeight;
    const int nYPixels = rFSD.mnHeight;
    hb_font_set_scale( pHbParent, nXPixels * HB_UNITS, -nYPixels * HB_UNITS );
    hb_font_set_ppem( pHbParent, nXPixels, nYPixels );
    mpHbFont = hb_font_create_sub_font( pHbParent );
    hb_font_destroy( pHbParent );

    hb_font_funcs_t* pFuncs = hb_font_funcs_create();
    hb_font_funcs_set_nominal_glyph_func( pFuncs, hbGetGlyph, NULL, NULL );
    hb_font_funcs_set_glyph_h_advance_func( pFuncs, hbGetAdvance, NULL, NULL );
    hb_font_set_funcs( mpHbFont, pFuncs, &rServerFont, NULL );
    hb_font_funcs_destroy( pFuncs );
}

// -----------------------------------------------------------------------

HbLayoutEngine::~HbLayoutEngine()
{
    hb_buffer_destroy( mpHbBuffer );
    hb_font_destroy( mpHbFont );
}

// -----------------------------------------------------------------------

static bool lcl_CharIsJoiner(sal_Unicode cChar)
{
	return ((cChar == 0x200C) || (cChar == 0x200D));
}

static bool lcl_CharIsMark(sal_Unicode cChar)
{
    return IsDiacritic( cChar ) && ((U_GET_GC_MASK( cChar ) & U_GC_M_MASK) != 0);
}

bool HbLayoutEngine::operator()( ServerFontLayout& rLayout, ImplLayoutArgs& rArgs )
{
    FreetypeServerFont& rFont = reinterpret_cast<FreetypeServerFont&>(rLayout.GetServerFont());

    UErrorCode rcI18n = U_ZERO_ERROR;

    struct GlyphPos{ double fX, fY; };
    std::vector<GlyphPos> aPositions;

    Point aNewPos( 0, 0 );
    for( int nGlyphCount = 0;; )
    {
        int nMinRunPos, nEndRunPos;
        bool bRightToLeft;
        if( !rArgs.GetNextRun( &nMinRunPos, &nEndRunPos, &bRightToLeft ) )
            break;

        // find matching script
        // TODO: split up bidi run into script runs
        int eScriptCode = USCRIPT_COMMON;
        for( int i = nMinRunPos; i < nEndRunPos; )
        {
            UChar32 nChar;
            U16_NEXT( rArgs.mpStr, i, nEndRunPos, nChar );
            const int eCharScript = uscript_getScript( nChar, &rcI18n );
            if( eCharScript <= USCRIPT_INHERITED )
                continue;
            eScriptCode = eCharScript;
            if( eScriptCode != USCRIPT_LATIN )
                break;
        }

        // only for the kashida decision, where a run without a script keeps the one before it
        if( eScriptCode > USCRIPT_INHERITED )
            meScriptCode = eScriptCode;

        hb_buffer_clear_contents( mpHbBuffer );
        hb_buffer_set_script( mpHbBuffer, hb_script_from_string( uscript_getShortName( static_cast<UScriptCode>(eScriptCode) ), -1 ) );
        hb_buffer_set_direction( mpHbBuffer, bRightToLeft ? HB_DIRECTION_RTL : HB_DIRECTION_LTR );
        // HB_BUFFER_FLAG_BOT would put a dotted circle before a leading mark
        int nFlags = HB_BUFFER_FLAG_PRESERVE_DEFAULT_IGNORABLES;
        if( nEndRunPos == rArgs.mnLength )
            nFlags |= HB_BUFFER_FLAG_EOT;
        hb_buffer_set_flags( mpHbBuffer, static_cast<hb_buffer_flags_t>(nFlags) );
        // glyph fallback and the cluster detection below need the char of each glyph
        hb_buffer_set_cluster_level( mpHbBuffer, HB_BUFFER_CLUSTER_LEVEL_CHARACTERS );
        hb_buffer_add_utf16( mpHbBuffer, reinterpret_cast<const uint16_t*>(rArgs.mpStr), rArgs.mnLength,
            nMinRunPos, nEndRunPos - nMinRunPos );
        if( !hb_shape_full( mpHbFont, mpHbBuffer, aArabicFeatures, (eScriptCode == USCRIPT_ARABIC) ? 2 : 0, NULL ) || !hb_buffer_allocation_successful( mpHbBuffer ) )
            return false;

        unsigned int nGlyphs = 0;
        hb_glyph_info_t* pGlyphInfos = hb_buffer_get_glyph_infos( mpHbBuffer, &nGlyphs );
        hb_glyph_position_t* pHbPos = hb_buffer_get_glyph_positions( mpHbBuffer, NULL );
        const int nRawRunGlyphCount = nGlyphs;

        for( int i = 0; i < nRawRunGlyphCount; ++i )
        {
            const sal_Unicode cChar = rArgs.mpStr[ pGlyphInfos[i].cluster ];
            if( lcl_CharIsJoiner( cChar ) && (pGlyphInfos[i].codepoint == static_cast<hb_codepoint_t>(rFont.GetRawGlyphIndex( cChar ))) )
            {
                pGlyphInfos[i].codepoint = DELETED_GLYPH;
                pHbPos[i].x_advance = 0;
            }
            else if( lcl_CharIsMark( cChar ) )
            {
                // marks get no width below, so they must not move the pen either
                pHbPos[i].x_advance = 0;
                if( !pGlyphInfos[i].codepoint )
                    pHbPos[i].x_offset = pHbPos[i].y_offset = 0;
            }
        }

        // pen positions, with the end of the run as last entry
        aPositions.resize( nRawRunGlyphCount + 1 );
        double fPenX = aNewPos.X(), fPenY = aNewPos.Y();
        for( int i = 0; i < nRawRunGlyphCount; ++i )
        {
            aPositions[i].fX = fPenX + static_cast<double>(pHbPos[i].x_offset) / HB_UNITS;
            aPositions[i].fY = fPenY + static_cast<double>(pHbPos[i].y_offset) / HB_UNITS;
            fPenX += static_cast<double>(pHbPos[i].x_advance) / HB_UNITS;
            fPenY += static_cast<double>(pHbPos[i].y_advance) / HB_UNITS;
        }
        aPositions[nRawRunGlyphCount].fX = fPenX;
        aPositions[nRawRunGlyphCount].fY = fPenY;

        // layout bidi/script runs and export them to a ServerFontLayout
        // convert results to GlyphItems
        int nLastCharPos = -1;
        int nClusterMinPos = -1;
        int nClusterMaxPos = -1;
        bool bClusterStart = true;
        int nFilteredRunGlyphCount = 0;
        const GlyphPos* pPos = &aPositions[0];
        for( int i = 0; i < nRawRunGlyphCount; ++i, ++pPos )
        {
            sal_GlyphId nGlyphIndex = pGlyphInfos[i].codepoint;
            if( nGlyphIndex == DELETED_GLYPH )
                continue;

            const int nCharPos = pGlyphInfos[i].cluster;

            // if needed request glyph fallback by updating LayoutArgs
            if( !nGlyphIndex )
            {
                if( nCharPos >= 0 )
                {
                    rArgs.NeedFallback( nCharPos, bRightToLeft );
                    if ( (nCharPos > 0) && lcl_CharIsJoiner(rArgs.mpStr[nCharPos-1]) )
                        rArgs.NeedFallback( nCharPos-1, bRightToLeft );
                    else if ( (nCharPos + 1 < nEndRunPos) && lcl_CharIsJoiner(rArgs.mpStr[nCharPos+1]) )
                        rArgs.NeedFallback( nCharPos+1, bRightToLeft );
                }

                if( SAL_LAYOUT_FOR_FALLBACK & rArgs.mnFlags )
                    continue;
            }


            // apply vertical flags, etc.
			bool bDiacritic = false;
            if( nCharPos >= 0 )
            {
                sal_UCS4 aChar = rArgs.mpStr[ nCharPos ];
#if 0 // TODO: enable if some unicodes>0xFFFF should need glyph flags!=0
                if( (aChar >= 0xD800) && (aChar <= 0xDFFF) )
                {
                    if( cChar >= 0xDC00 ) // this part of a surrogate pair was already processed
                        continue;
                    // calculate unicode scalar value of surrogate pair
                    aChar = 0x10000 + ((aChar - 0xD800) << 10);
                    sal_UCS4 aLow = rArgs.mpStr[ nCharPos+1 ];
                    aChar += aLow & 0x03FF;
                }
#endif
                nGlyphIndex = rFont.FixupGlyphIndex( nGlyphIndex, aChar );

                // #i99367# HACK: try to detect all diacritics
				if( aChar>=0x0300 && aChar<0x2100 )
					bDiacritic = IsDiacritic( aChar );
            }

            // get glyph position and its metrics
            aNewPos = Point( (int)(pPos->fX+0.5), (int)(pPos->fY+0.5) );
            const GlyphMetric& rGM = rFont.GetGlyphMetric( nGlyphIndex );
            int nGlyphWidth = rGM.GetCharWidth();
            int nNewWidth = nGlyphWidth;
            if( nGlyphWidth <= 0 )
                bDiacritic |= true;
            // #i99367# force all diacritics to zero width
            // TODO: we need mnOrigWidth/mnLogicWidth/mnNewWidth
            else if( bDiacritic )
                nGlyphWidth = nNewWidth = 0;
            else
            {
                // Hack, find next +ve width glyph and calculate current
                // glyph width by subtracting the two positions
                const GlyphPos* pNextPos = pPos+1;
                for ( int j = i + 1; j <= nRawRunGlyphCount; ++j, ++pNextPos )
                {
                    if ( j == nRawRunGlyphCount )
                    {
                        nNewWidth = static_cast<int>(pNextPos->fX - pPos->fX);
                        break;
                    }

                    const sal_GlyphId nNextGlyphIndex = pGlyphInfos[j].codepoint;
                    if( nNextGlyphIndex == DELETED_GLYPH )
                        continue;

                    const GlyphMetric& rNextGM = rFont.GetGlyphMetric( nNextGlyphIndex );
                    int nNextGlyphWidth = rNextGM.GetCharWidth();
                    if ( (nNextGlyphWidth > 0) && (pHbPos[j].x_advance != 0) )
                    {
                        nNewWidth = static_cast<int>(pNextPos->fX - pPos->fX);
                        break;
                    }
                }
            }

            // heuristic to detect glyph clusters
			bool bInCluster = true;
            if( nLastCharPos == -1 )
            {
				nClusterMinPos = nClusterMaxPos = nCharPos;
				bInCluster = false;
            }
            else if( !bRightToLeft )
			{
				// left-to-right case
				if( nClusterMinPos > nCharPos )
					nClusterMinPos = nCharPos;		// extend cluster
				else if( nCharPos <= nClusterMaxPos )
					/*NOTHING*/;					// inside cluster
				else if( bDiacritic )
					nClusterMaxPos = nCharPos;		// add diacritic to cluster
				else {
					nClusterMinPos = nClusterMaxPos = nCharPos;	// new cluster
					bInCluster = false;
				}
			}
			else
			{
				// right-to-left case
				if( nClusterMaxPos < nCharPos )
					nClusterMaxPos = nCharPos;		// extend cluster
				else if( nCharPos >= nClusterMinPos )
					/*NOTHING*/;					// inside cluster
				else if( bDiacritic )
				{
					nClusterMinPos = nCharPos;		// HarfBuzz often has [diacritic* baseglyph*]
					if( bClusterStart ) {
						nClusterMaxPos = nCharPos;
						bInCluster = false;
					}
				}
				else
				{
					nClusterMinPos = nClusterMaxPos = nCharPos;	// new cluster
					bInCluster = !bClusterStart;
				}
            }

            long nGlyphFlags = 0;
            if( bInCluster )
                nGlyphFlags |= GlyphItem::IS_IN_CLUSTER;
            if( bRightToLeft )
                nGlyphFlags |= GlyphItem::IS_RTL_GLYPH;
            if( bDiacritic )
                nGlyphFlags |= GlyphItem::IS_DIACRITIC;

            // add resulting glyph item to layout
            GlyphItem aGI( nCharPos, nGlyphIndex, aNewPos, nGlyphFlags, nGlyphWidth );
            aGI.mnNewWidth = nNewWidth;
            rLayout.AppendGlyph( aGI );
            ++nFilteredRunGlyphCount;
            nLastCharPos = nCharPos;
            bClusterStart = !aGI.IsDiacritic(); // TODO: only needed in RTL-codepath
        }
        aNewPos = Point( (int)(pPos->fX+0.5), (int)(pPos->fY+0.5) );
        nGlyphCount += nFilteredRunGlyphCount;
    }

    // sort glyphs in visual order
    // and then in logical order (e.g. diacritics after cluster start)
    rLayout.SortGlyphItems();

    // determine need for kashida justification
    if( (rArgs.mpDXArray || rArgs.mnLayoutWidth)
    &&  ((meScriptCode == USCRIPT_ARABIC) || (meScriptCode == USCRIPT_SYRIAC)) )
        rArgs.mnFlags |= SAL_LAYOUT_KASHIDA_JUSTIFICATON;

    return true;
}

// =======================================================================

ServerFontLayoutEngine* FreetypeServerFont::GetLayoutEngine()
{
    // find best layout engine for font, platform, script and language
    if( !mpLayoutEngine && FT_IS_SFNT( maFaceFT ) )
        mpLayoutEngine = new HbLayoutEngine( *this );

    return mpLayoutEngine;
}

// =======================================================================
