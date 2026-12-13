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

#include "light.h"
#include "engine.h"
#include "tile.h"

LightSystem g_light;

extern Engine g_engine;

//The shown world light moves one step towards the server's value per second
static const Uint32 LIGHT_FADE_STEP_TIME = 1000;

static bool fadeLightValue(Sint32& shown, Sint32 target, Sint32 steps)
{
	if(shown < target)
	{
		shown = UTIL_min<Sint32>(shown + steps, target);
		return true;
	}
	else if(shown > target)
	{
		shown = UTIL_max<Sint32>(shown - steps, target);
		return true;
	}
	return false;
}

LightSystem::LightSystem()
{
	m_light[0] = 0;
	m_light[1] = 0;
	for(Sint32 i = 0; i < 4; ++i)
	{
		m_targetLight[i] = 0;
		m_shownLight[i] = 0;
	}
	m_targetLight[0] = -1;
	m_fadeTicks = 0;
	m_floorTiles = NULL;

	m_lightRed = 255;
	m_lightGreen = 255;
	m_lightBlue = 255;
	m_lightAmbient = 0;
}

void LightSystem::setGlobalLight(Uint16 intensity, Uint16 color, Uint8 z)
{
	m_light[0] = intensity;
	m_light[1] = color;

	Uint8 red, green, blue;
	colorFrom8bit(SDL_static_cast(Uint8, color), red, green, blue);

	//The first world light after login is shown at once, later ones fade in
	bool showAtOnce = (m_targetLight[0] == -1);
	m_targetLight[0] = SDL_static_cast(Sint32, UTIL_min<Uint16>(intensity, 255));
	m_targetLight[1] = SDL_static_cast(Sint32, red);
	m_targetLight[2] = SDL_static_cast(Sint32, green);
	m_targetLight[3] = SDL_static_cast(Sint32, blue);
	if(showAtOnce)
	{
		for(Sint32 i = 0; i < 4; ++i)
			m_shownLight[i] = m_targetLight[i];
		m_fadeTicks = SDL_GetTicks();
	}
	changeFloor(z);
}

void LightSystem::resetGlobalLight()
{
	m_targetLight[0] = -1;
}

bool LightSystem::fadeGlobalLight()
{
	Uint32 now = SDL_GetTicks();
	Uint32 steps = (now - m_fadeTicks) / LIGHT_FADE_STEP_TIME;
	if(steps == 0)
		return false;

	m_fadeTicks += steps * LIGHT_FADE_STEP_TIME;
	if(m_targetLight[0] == -1)
		return false;

	Sint32 fadeSteps = SDL_static_cast(Sint32, UTIL_min<Uint32>(steps, 255));
	bool changed = false;
	for(Sint32 i = 0; i < 4; ++i)
	{
		if(fadeLightValue(m_shownLight[i], m_targetLight[i], fadeSteps))
			changed = true;
	}
	return changed;
}

void LightSystem::changeFloor(Uint8 z)
{
	static const float inv255f = (1.0f / 255.0f);
	Sint32 red, green, blue, staticRed, staticGreen, staticBlue;
	if(z <= GAME_PLAYER_FLOOR)
	{
		Sint32 ambientBrightness = m_shownLight[0];
		red = (m_shownLight[1] * ambientBrightness) / 255;
		green = (m_shownLight[2] * ambientBrightness) / 255;
		blue = (m_shownLight[3] * ambientBrightness) / 255;
		staticRed = 200;
		staticGreen = 200;
		staticBlue = 255;
	}
	else
	{
		red = 0;
		green = 0;
		blue = 0;
		staticRed = 255;
		staticGreen = 255;
		staticBlue = 255;
	}

	float ambientLight = g_engine.getAmbientLight() * (1.0f - ((((red + green + blue) * 342) >> 10) * inv255f)) * inv255f;
	red += SDL_static_cast(Sint32, staticRed * ambientLight);
	green += SDL_static_cast(Sint32, staticGreen * ambientLight);
	blue += SDL_static_cast(Sint32, staticBlue * ambientLight);

	m_lightRed = SDL_static_cast(Uint8, UTIL_min<Sint32>(red, 255));
	m_lightGreen = SDL_static_cast(Uint8, UTIL_min<Sint32>(green, 255));
	m_lightBlue = SDL_static_cast(Uint8, UTIL_min<Sint32>(blue, 255));
	m_lightAmbient = g_engine.getAmbientLight();
}

void LightSystem::addLightSource(Sint32 x, Sint32 y, Uint16 light[2])
{
	Sint32 rad = SDL_static_cast(Sint32, light[0]);
	float radius = SDL_static_cast(float, rad);
	Uint8 r, g, b;
	colorFrom8bit(SDL_static_cast(Uint8, light[1]), r, g, b);

	//Adjust with local creature offset
	x -= m_offsetX;
	y -= m_offsetY;

	Sint32 offsetX = (x % 32);
	Sint32 offsetY = (y % 32);
	x = (x / 32) + 1;
	y = (y / 32) + 1;

	float Xinfluence = offsetX * 0.03125f;
	float Yinfluence = offsetY * 0.03125f;

	Sint32 x_start = UTIL_max<Sint32>(x - rad, 0);
	Sint32 x_end = UTIL_min<Sint32>(x + rad + (offsetX > 0 ? 1 : 0), GAME_MAP_WIDTH);
	Sint32 y_start = UTIL_max<Sint32>(y - rad, 0);
	Sint32 y_end = UTIL_min<Sint32>(y + rad + (offsetY > 0 ? 1 : 0), GAME_MAP_HEIGHT);
	if(x_start >= x_end || y_start >= y_end)
		return;

	Sint32 j = y_start;
	do
	{
		float y_res = (j - y) - Yinfluence;
		y_res *= y_res;

		Sint32 index = ((j * GAME_MAP_WIDTH) + x_start);
		Sint32 i = x_start;
		do
		{
			float x_res = (i - x) - Xinfluence;
			#ifdef __USE_SSE__
			float distance = (radius - _mm_cvtss_f32(_mm_rcp_ss(_mm_rsqrt_ss(_mm_set_ss(SDL_static_cast(float, (x_res * x_res) + y_res)))))) * 0.2f;
			#else
			float distance = (radius - SDL_sqrtf(SDL_static_cast(float, (x_res * x_res) + y_res))) * 0.2f;
			#endif
			if(distance > 0.0f)
			{
				//On a square without ground on the light's own floor the light is a fifth weaker
				if(m_floorTiles && (!m_floorTiles[j][i] || !m_floorTiles[j][i]->hasGround()))
					distance *= 0.8f;

				//Close to a strong light its colour brightens towards white, each part up to 255
				m_lightMap[index].r = UTIL_max<Uint8>(m_lightMap[index].r, SDL_static_cast(Uint8, UTIL_min<float>(r * distance, 255.0f)));
				m_lightMap[index].g = UTIL_max<Uint8>(m_lightMap[index].g, SDL_static_cast(Uint8, UTIL_min<float>(g * distance, 255.0f)));
				m_lightMap[index].b = UTIL_max<Uint8>(m_lightMap[index].b, SDL_static_cast(Uint8, UTIL_min<float>(b * distance, 255.0f)));
			}
			++index;
		} while(++i < x_end);
	} while(++j < y_end);
}

void LightSystem::dimLightMap(Uint8 percent)
{
	//Every square of the light map at this percent of its light; 80 is the 7.72 client's four fifths
	for(Sint32 i = 0; i < (GAME_MAP_WIDTH * GAME_MAP_HEIGHT); ++i)
	{
		m_lightMap[i].r = SDL_static_cast(Uint8, (SDL_static_cast(Sint32, m_lightMap[i].r) * percent) / 100);
		m_lightMap[i].g = SDL_static_cast(Uint8, (SDL_static_cast(Sint32, m_lightMap[i].g) * percent) / 100);
		m_lightMap[i].b = SDL_static_cast(Uint8, (SDL_static_cast(Sint32, m_lightMap[i].b) * percent) / 100);
	}
}

void LightSystem::resetLightSource(Sint32 x, Sint32 y, bool translucent)
{
	Sint32 index = ((y * GAME_MAP_WIDTH) + x);
	LightMap& cell = m_lightMap[index];
	if(translucent)
	{
		//Light from the floor below still shows through a translucent square, a fifth weaker
		cell.r = UTIL_max<Uint8>(m_lightRed, SDL_static_cast(Uint8, (SDL_static_cast(Sint32, cell.r) * 4) / 5));
		cell.g = UTIL_max<Uint8>(m_lightGreen, SDL_static_cast(Uint8, (SDL_static_cast(Sint32, cell.g) * 4) / 5));
		cell.b = UTIL_max<Uint8>(m_lightBlue, SDL_static_cast(Uint8, (SDL_static_cast(Sint32, cell.b) * 4) / 5));
	}
	else
	{
		cell.r = m_lightRed;
		cell.g = m_lightGreen;
		cell.b = m_lightBlue;
	}
}

void LightSystem::setLightThroughFloorAbove(Sint32 x, Sint32 y)
{
	//The world light shining down through a translucent square of the surface, even underground
	Sint32 brightness = UTIL_max<Sint32>(0, UTIL_min<Sint32>(m_shownLight[0] - 1, 255));
	Sint32 index = ((y * GAME_MAP_WIDTH) + x);
	m_lightMap[index].r = SDL_static_cast(Uint8, (m_shownLight[1] * brightness) / 255);
	m_lightMap[index].g = SDL_static_cast(Uint8, (m_shownLight[2] * brightness) / 255);
	m_lightMap[index].b = SDL_static_cast(Uint8, (m_shownLight[3] * brightness) / 255);
}

void LightSystem::initLightMap(Sint32 offsetX, Sint32 offsetY, Uint8 floorZ)
{
	if(fadeGlobalLight() || g_engine.getAmbientLight() != m_lightAmbient)
		changeFloor(floorZ);

	for(Sint32 i = 0; i < (GAME_MAP_WIDTH * GAME_MAP_HEIGHT); ++i)
	{
		m_lightMap[i].r = m_lightRed;
		m_lightMap[i].g = m_lightGreen;
		m_lightMap[i].b = m_lightBlue;
	}
	m_offsetX = offsetX;
	m_offsetY = offsetY;
}

Uint8 LightSystem::getLightSourceAverage(Sint32 x, Sint32 y)
{
	Sint32 index = ((y * GAME_MAP_WIDTH) + x);
	return SDL_static_cast(Uint8, ((SDL_static_cast(Sint32, m_lightMap[index].r) + SDL_static_cast(Sint32, m_lightMap[index].g) + SDL_static_cast(Sint32, m_lightMap[index].b)) * 342) >> 10);
}
