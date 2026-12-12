/*
  The Forgotten Client
  Copyright (C) 2020 Saiyans King

  This software is provided 'as-is', without any express or implied
  warranty.  In no event will the authors be held liable for any damages
  arising from the use of this software.

  Permission is granted to anyone to use this software for any purpose,
  including commercial applications, and to alter it and redistribute it
  freely, subject to the following restrictions:

  1. The origin of this software must not be misrepresented; you must not
     claim that you wrote the original software. If you use this software
     in a product, an acknowledgment in the product documentation would be
     appreciated but is not required.
  2. Altered source versions must be plainly marked as such, and must not be
     misrepresented as being the original software.
  3. This notice may not be removed or altered from any source distribution.
*/

#include "animatedText.h"
#include "engine.h"

extern Engine g_engine;
extern Uint32 g_frameTime;

AnimatedText::AnimatedText(const Position& pos, Uint8 color, const std::string& text)
{
	setText(text);
	m_position = pos;

	m_startTime = g_frameTime;

	m_color = color;
	colorFrom8bit(m_color, m_red, m_green, m_blue);
}

bool AnimatedText::canBeDeleted()
{
	if((g_frameTime - m_startTime) >= ANIMATEDTEXT_STAY_TIME)
		return true;
	else
		return false;
}

void AnimatedText::setText(const std::string text)
{
	m_text = std::move(text);
	m_cachedHalfTextSize = g_engine.calculateFontWidth(CLIENT_FONT_OUTLINED, m_text) / 2;
}

void AnimatedText::render(Sint32 posX, Sint32 posY, float scale, Sint32 elevation, Sint32 boundLeft, Sint32 boundTop, Sint32 boundRight, Sint32 boundBottom)
{
	// As in the original 7.72 client: the number starts centred on its square, raised by what lies on
	// the square, and climbs 2 pixels every 100 ms for its second on screen. posX is the square's
	// centre and posY its top edge, both already scaled; the offsets here are in map pixels.
	Sint32 phase = UTIL_min<Sint32>(9, SDL_static_cast(Sint32, (g_frameTime - m_startTime) / 100));
	posX -= SDL_static_cast(Sint32, elevation * scale);
	posY -= SDL_static_cast(Sint32, (elevation + (2 * phase)) * scale);
	if(posX - SDL_static_cast(Sint32, m_cachedHalfTextSize + 1) <= boundLeft)
		posX = boundLeft + m_cachedHalfTextSize + 1;
	if(posY <= boundTop)
		posY = boundTop + 1;
	if(posX + SDL_static_cast(Sint32, m_cachedHalfTextSize + 1) >= boundRight)
		posX = boundRight - m_cachedHalfTextSize - 1;
	if(posY + 14 >= boundBottom)
		posY = boundBottom - 15;

	g_engine.drawFont(CLIENT_FONT_OUTLINED, posX - m_cachedHalfTextSize, posY, m_text, m_red, m_green, m_blue, CLIENT_FONT_ALIGN_LEFT);
}
