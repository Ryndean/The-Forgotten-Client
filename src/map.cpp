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

#include "map.h"
#include "automap.h"
#include "engine.h"
#include "tile.h"
#include "creature.h"
#include "effect.h"
#include "distanceEffect.h"
#include "animatedText.h"
#include "staticText.h"
#include "light.h"

#include <algorithm>

Map g_map;
extern Automap g_automap;
extern Engine g_engine;
extern LightSystem g_light;
extern Uint32 g_frameTime;

static Direction getStepDirection(Sint32 dx, Sint32 dy)
{
	if(dx > 0)
		return (dy < 0 ? DIRECTION_NORTHEAST : (dy > 0 ? DIRECTION_SOUTHEAST : DIRECTION_EAST));
	else if(dx < 0)
		return (dy < 0 ? DIRECTION_NORTHWEST : (dy > 0 ? DIRECTION_SOUTHWEST : DIRECTION_WEST));

	return (dy < 0 ? DIRECTION_NORTH : DIRECTION_SOUTH);
}

Map::Map()
{
}

Map::~Map()
{
	Sint32 z = 0;
	do
	{
		std::vector<DistanceEffect*>& distanceEffects = m_distanceEffects[z];
		for(std::vector<DistanceEffect*>::iterator it = distanceEffects.begin(), end = distanceEffects.end(); it != end; ++it)
			delete (*it);

		distanceEffects.clear();
		Sint32 y = 0;
		do
		{
			Sint32 x = 0;
			do
			{
				Tile* tile = m_tiles[z][y][x];
				if(tile)
					delete tile;
			} while(++x < GAME_MAP_WIDTH);
		} while(++y < GAME_MAP_HEIGHT);
	} while(++z <= GAME_MAP_FLOORS);

	for(knownCreatures::iterator it = m_knownCreatures.begin(), end = m_knownCreatures.end(); it != end; ++it)
		delete it->second;

	m_knownCreatures.clear();
	for(std::vector<AnimatedText*>::iterator it = m_animatedTexts.begin(), end = m_animatedTexts.end(); it != end; ++it)
		delete (*it);

	m_animatedTexts.clear();
	for(std::vector<StaticText*>::iterator it = m_staticTexts.begin(), end = m_staticTexts.end(); it != end; ++it)
		delete (*it);

	m_staticTexts.clear();
}

Tile* Map::getTile(const Position& position)
{
	Sint16 offset = Position::getOffsetZ(m_centerPosition, position);
	Sint32 posX = Position::getOffsetX(position, m_centerPosition) + (MAP_WIDTH_OFFSET - 1) - offset;
	Sint32 posY = Position::getOffsetY(position, m_centerPosition) + (MAP_HEIGHT_OFFSET - 1) - offset;
	if(SDL_static_cast(Uint32, posX) >= GAME_MAP_WIDTH || SDL_static_cast(Uint32, posY) >= GAME_MAP_HEIGHT)
		return NULL;

	return m_tiles[position.z][posY][posX];
}

Tile* Map::getTileOrCreate(const Position& position)
{
	Sint16 offset = Position::getOffsetZ(m_centerPosition, position);
	Sint32 posX = Position::getOffsetX(position, m_centerPosition) + (MAP_WIDTH_OFFSET - 1) - offset;
	Sint32 posY = Position::getOffsetY(position, m_centerPosition) + (MAP_HEIGHT_OFFSET - 1) - offset;
	if(SDL_static_cast(Uint32, posX) >= GAME_MAP_WIDTH || SDL_static_cast(Uint32, posY) >= GAME_MAP_HEIGHT)
		return NULL;

	Tile*& tile = m_tiles[position.z][posY][posX];
	if(!tile)
		tile = new Tile(position);

	return tile;
}

Tile* Map::resetTile(const Position& position, Sint32 offset)
{
	Sint32 posX = Position::getOffsetX(position, m_centerPosition) + (MAP_WIDTH_OFFSET - 1) - offset;
	Sint32 posY = Position::getOffsetY(position, m_centerPosition) + (MAP_HEIGHT_OFFSET - 1) - offset;
	if(SDL_static_cast(Uint32, posX) >= GAME_MAP_WIDTH || SDL_static_cast(Uint32, posY) >= GAME_MAP_HEIGHT)
	{
		SDL_snprintf(g_buffer, sizeof(g_buffer), "Tile Pos: %d, %d, %d\nPlayer Pos: %d, %d, %d\nRows: %d, %d\nOffset: %d", position.x, position.y, position.z, m_centerPosition.x, m_centerPosition.y, m_centerPosition.z, posX, posY, offset);
		UTIL_MessageBox(true, g_buffer);
		return NULL;
	}

	Tile*& tile = m_tiles[position.z][posY][posX];
	if(tile)
		tile->reset();
	else
	{
		tile = new Tile(position);
		return tile;
	}
	
	return tile;
}

void Map::cleanTile(const Position& position, Sint32 offset)
{
	Sint32 posX = Position::getOffsetX(position, m_centerPosition) + (MAP_WIDTH_OFFSET - 1) - offset;
	Sint32 posY = Position::getOffsetY(position, m_centerPosition) + (MAP_HEIGHT_OFFSET - 1) - offset;
	if(SDL_static_cast(Uint32, posX) >= GAME_MAP_WIDTH || SDL_static_cast(Uint32, posY) >= GAME_MAP_HEIGHT)
		return;

	Tile*& tile = m_tiles[position.z][posY][posX];
	if(tile)
	{
		delete tile;
		tile = NULL;
	}
}

void Map::update()
{
	Effect::update();
	checkMagicEffects();
	checkDistanceEffects();
	if(!m_localCreature) //If somehow we don't have localcreature avoid crashing
		return;

	m_localCreature->update();
}

void Map::render()
{
	if(!m_localCreature) //If somehow we don't have localcreature avoid crashing
		return;

	if(m_needUpdateCache)
		updateCacheMap();

	Sint32 offsetX = -m_localCreature->getOffsetX(true);
	Sint32 offsetY = -m_localCreature->getOffsetY(true);
	if(g_engine.getLightMode() != CLIENT_LIGHT_MODE_NONE)
		g_light.initLightMap(offsetX, offsetY, getCentralPosition().z);

	auto& renderer = g_engine.getRender();
	renderer->beginGameScene();
	Sint32 z = m_cachedLastVisibleFloor;
	do
	{
		g_light.setLightFloor(m_tiles[z]);
		if(g_engine.getLightMode() != CLIENT_LIGHT_MODE_NONE)
		{
			//As in the 7.72 client, each floor above the deepest one starts every square that has ground
			//again from the world light; a translucent square keeps a fifth less of the light from below.
			//On floor 8 the world light shines through translucent surface squares (the sea) above.
			bool resetGrounds = (z != m_cachedLastVisibleFloor);
			bool underSurface = (z == GAME_PLAYER_FLOOR + 1 && getCentralPosition().z <= GAME_PLAYER_FLOOR + GAME_MAP_AWARERANGE);
			if(resetGrounds || underSurface)
			{
				Sint32 y = 0;
				do
				{
					Sint32 x = 0;
					do
					{
						if(resetGrounds)
						{
							Tile* groundTile = m_tiles[z][y][x];
							if(groundTile && groundTile->hasGround())
								g_light.resetLightSource(x, y, groundTile->hasTranslucentLight());
						}
						if(underSurface && x > 0 && y > 0)
						{
							Tile* surfaceTile = m_tiles[GAME_PLAYER_FLOOR][y - 1][x - 1];
							if(surfaceTile && surfaceTile->hasTranslucentLight())
								g_light.setLightThroughFloorAbove(x, y);
						}
					} while(++x < GAME_MAP_WIDTH);
				} while(++y < GAME_MAP_HEIGHT);
			}
		}

		//Column by column, west to east, each column north to south, as the 7.72 client draws the map.
		//So of two tiles that touch at a corner, the south-west one is drawn first: a big item there
		//goes under a corpse or creature north-east of it, not over it.
		Sint32 posX = -32 + offsetX, x = 0;
		do
		{
			Sint32 posY = -32 + offsetY, y = 0;
			do
			{
				Tile* tile = m_tiles[z][y][x];
				if(tile)
					tile->render(posX, posY, (m_cachedFirstFullGrounds[y][x] >= z));
				posY += 32;
			} while(++y < GAME_MAP_HEIGHT);
			posX += 32;
		} while(++x < GAME_MAP_WIDTH);

		Sint32 offsetZ = (z - SDL_static_cast(Sint32, m_centerPosition.z));
		std::vector<DistanceEffect*>& distanceEffects = m_distanceEffects[z];
		for(std::vector<DistanceEffect*>::iterator it = distanceEffects.begin(); it != distanceEffects.end();)
		{
			DistanceEffect* distanceEffect = (*it);
			if(distanceEffect->isDelayed())
			{
				++it;
				continue;
			}

			float flightProgress = distanceEffect->getFlightProgress();
			if(flightProgress > 1.f)
			{
				delete (*it);
				it = distanceEffects.erase(it);
			}
			else
			{
				const Position& fromPos = distanceEffect->getFromPos();
				const Position& toPos = distanceEffect->getToPos();

				Sint32 screenxFrom = ((Position::getOffsetX(fromPos, m_centerPosition) + (MAP_WIDTH_OFFSET - 2) + offsetZ) * 32) + offsetX;
				Sint32 screenyFrom = ((Position::getOffsetY(fromPos, m_centerPosition) + (MAP_HEIGHT_OFFSET - 2) + offsetZ) * 32) + offsetY;

				Sint32 screenxTo = ((Position::getOffsetX(toPos, m_centerPosition) + (MAP_WIDTH_OFFSET - 2) + offsetZ) * 32) + offsetX;
				Sint32 screenyTo = ((Position::getOffsetY(toPos, m_centerPosition) + (MAP_HEIGHT_OFFSET - 2) + offsetZ) * 32) + offsetY;

				Sint32 screenx = screenxFrom + SDL_static_cast(Sint32, (screenxTo - screenxFrom) * flightProgress);
				Sint32 screeny = screenyFrom + SDL_static_cast(Sint32, (screenyTo - screenyFrom) * flightProgress);
				distanceEffect->render(screenx, screeny);
				++it;
			}
		}
	} while(--z >= m_cachedFirstVisibleFloor);
	g_light.setLightFloor(NULL);
	if(g_engine.getLightMode() != CLIENT_LIGHT_MODE_NONE)
	{
		if(g_engine.getLevelSeparator() != 100)
		{
			float brightness = g_engine.getLevelSeparator() / 100.f;
			Sint32 y = 0;
			do
			{
				Sint32 x = 0;
				#if ((GAME_MAP_WIDTH % 2) == 0)//Check if we can unroll it by 2
				do
				{
					if(m_cachedFirstGrounds[y][x + 0] > SDL_static_cast(Sint32, getCentralPosition().z))
						g_light.setLightSource(x + 0, y, brightness);

					if(m_cachedFirstGrounds[y][x + 1] > SDL_static_cast(Sint32, getCentralPosition().z))
						g_light.setLightSource(x + 1, y, brightness);

					x += 2;
				} while(x < GAME_MAP_WIDTH);
				#else
				do
				{
					if(m_cachedFirstGrounds[y][x] > SDL_static_cast(Sint32, getCentralPosition().z))
						g_light.setLightSource(x, y, brightness);
				} while(++x < GAME_MAP_WIDTH);
				#endif
			} while(++y < GAME_MAP_HEIGHT);
		}
	}
	renderer->endGameScene();
}

void Map::renderInformations(Sint32 px, Sint32 py, Sint32 pw, Sint32 ph, float scale, Sint32 scaledSize)
{
	if(!m_localCreature) //If somehow we don't have localcreature avoid crashing
		return;

	Sint32 offsetX;
	Sint32 offsetY;
	Sint32 tileOffsetX;
	Sint32 tileOffsetY;
	Sint32 startX;
	Sint32 startY;
	Sint32 endX;
	Sint32 endY;
	if(!m_localCreature->isWalking())
	{
		offsetX = 0;
		offsetY = 0;
		tileOffsetX = 0;
		tileOffsetY = 0;
		startX = 1;
		startY = 1;
		endX = (GAME_MAP_WIDTH - 2);
		endY = (GAME_MAP_HEIGHT - 2);
	}
	else if(m_localCreature->isPreWalking())
	{
		switch(m_localCreature->getWalkDirection())
		{
			case DIRECTION_EAST:
			{
				offsetX = -m_localCreature->getOffsetX(true);
				offsetY = 0;
				tileOffsetX = 32;
				tileOffsetY = 0;
				startX = 2;
				startY = 1;
				endX = (GAME_MAP_WIDTH - 1);
				endY = (GAME_MAP_HEIGHT - 2);
			}
			break;
			case DIRECTION_SOUTH:
			{
				offsetX = 0;
				offsetY = -m_localCreature->getOffsetY(true);
				tileOffsetX = 0;
				tileOffsetY = 32;
				startX = 1;
				startY = 2;
				endX = (GAME_MAP_WIDTH - 2);
				endY = (GAME_MAP_HEIGHT - 1);
			}
			break;
			case DIRECTION_WEST:
			{
				offsetX = -m_localCreature->getOffsetX(true);
				offsetY = 0;
				tileOffsetX = -32;
				tileOffsetY = 0;
				startX = 0;
				startY = 1;
				endX = (GAME_MAP_WIDTH - 3);
				endY = (GAME_MAP_HEIGHT - 2);
			}
			break;
			case DIRECTION_SOUTHWEST:
			{
				offsetX = -m_localCreature->getOffsetX(true);
				offsetY = -m_localCreature->getOffsetY(true);
				tileOffsetX = -32;
				tileOffsetY = 32;
				startX = 0;
				startY = 2;
				endX = (GAME_MAP_WIDTH - 3);
				endY = (GAME_MAP_HEIGHT - 1);
			}
			break;
			case DIRECTION_SOUTHEAST:
			{
				offsetX = -m_localCreature->getOffsetX(true);
				offsetY = -m_localCreature->getOffsetY(true);
				tileOffsetX = 32;
				tileOffsetY = 32;
				startX = 2;
				startY = 2;
				endX = (GAME_MAP_WIDTH - 1);
				endY = (GAME_MAP_HEIGHT - 1);
			}
			break;
			case DIRECTION_NORTHWEST:
			{
				offsetX = -m_localCreature->getOffsetX(true);
				offsetY = -m_localCreature->getOffsetY(true);
				tileOffsetX = -32;
				tileOffsetY = -32;
				startX = 0;
				startY = 0;
				endX = (GAME_MAP_WIDTH - 3);
				endY = (GAME_MAP_HEIGHT - 3);
			}
			break;
			case DIRECTION_NORTHEAST:
			{
				offsetX = -m_localCreature->getOffsetX(true);
				offsetY = -m_localCreature->getOffsetY(true);
				tileOffsetX = 32;
				tileOffsetY = -32;
				startX = 2;
				startY = 0;
				endX = (GAME_MAP_WIDTH - 1);
				endY = (GAME_MAP_HEIGHT - 3);
			}
			break;
			default://DIRECTION_NORTH
			{
				offsetX = 0;
				offsetY = -m_localCreature->getOffsetY(true);
				tileOffsetX = 0;
				tileOffsetY = -32;
				startX = 1;
				startY = 0;
				endX = (GAME_MAP_WIDTH - 2);
				endY = (GAME_MAP_HEIGHT - 3);
			}
			break;
		}
	}
	else
	{
		offsetX = -m_localCreature->getOffsetX();
		offsetY = -m_localCreature->getOffsetY();
		tileOffsetX = 0;
		tileOffsetY = 0;
		startX = 1;
		startY = 1;
		endX = (GAME_MAP_WIDTH - 2);
		endY = (GAME_MAP_HEIGHT - 2);
	}

	Sint32 fixedSize = scaledSize / 2;
	Sint32 z = SDL_static_cast(Sint32, m_centerPosition.z);
	Sint32 posY = offsetY + tileOffsetY, y = startY;
	do
	{
		Sint32 posX = offsetX + tileOffsetX + 16, x = startX;
		#if ((GAME_MAP_WIDTH % 4) == 0)//Check if we can unroll it by 4
		do
		{
			Tile* tile = m_tiles[z][y][x + 0];
			if(tile)
				tile->renderInformations(px, py, posX + 0, posY, scale, (m_cachedFirstVisibleGround[y][x + 0] >= z));

			tile = m_tiles[z][y][x + 1];
			if(tile)
				tile->renderInformations(px, py, posX + 32, posY, scale, (m_cachedFirstVisibleGround[y][x + 1] >= z));

			tile = m_tiles[z][y][x + 2];
			if(tile)
				tile->renderInformations(px, py, posX + 64, posY, scale, (m_cachedFirstVisibleGround[y][x + 2] >= z));

			tile = m_tiles[z][y][x + 3];
			if(tile)
				tile->renderInformations(px, py, posX + 96, posY, scale, (m_cachedFirstVisibleGround[y][x + 3] >= z));

			posX += 128;
			x += 4;
		} while(x < endX);
		#elif ((GAME_MAP_WIDTH % 3) == 0)//Check if we can unroll it by 3
		do
		{
			Tile* tile = m_tiles[z][y][x + 0];
			if(tile)
				tile->renderInformations(px, py, posX + 0, posY, scale, (m_cachedFirstVisibleGround[y][x + 0] >= z));

			tile = m_tiles[z][y][x + 1];
			if(tile)
				tile->renderInformations(px, py, posX + 32, posY, scale, (m_cachedFirstVisibleGround[y][x + 1] >= z));

			tile = m_tiles[z][y][x + 2];
			if(tile)
				tile->renderInformations(px, py, posX + 64, posY, scale, (m_cachedFirstVisibleGround[y][x + 2] >= z));

			posX += 96;
			x += 3;
		} while(x < endX);
		#elif ((GAME_MAP_WIDTH % 2) == 0)//Check if we can unroll it by 2
		do
		{
			Tile* tile = m_tiles[z][y][x + 0];
			if(tile)
				tile->renderInformations(px, py, posX + 0, posY, scale, (m_cachedFirstVisibleGround[y][x + 0] >= z));

			tile = m_tiles[z][y][x + 1];
			if(tile)
				tile->renderInformations(px, py, posX + 32, posY, scale, (m_cachedFirstVisibleGround[y][x + 1] >= z));

			posX += 64;
			x += 3;
		} while(x < endX);
		#else
		do
		{
			Tile* tile = m_tiles[z][y][x];
			if(tile)
				tile->renderInformations(px, py, posX, posY, scale, (m_cachedFirstVisibleGround[y][x] >= z));

			posX += 32;
		} while(++x < endX);
		#endif
		posY += 32;
	} while(++y < endY);

	if(g_engine.getLightMode() != CLIENT_LIGHT_MODE_NONE)
	{
		if(g_engine.getLightMode() == CLIENT_LIGHT_MODE_OLD)
			g_engine.getRender()->drawLightMap_old(g_light.getLightMap(), px + SDL_static_cast(Sint32, offsetX * scale), py + SDL_static_cast(Sint32, offsetY * scale), scaledSize, GAME_MAP_WIDTH, GAME_MAP_HEIGHT);
		else
			g_engine.getRender()->drawLightMap_new(g_light.getLightMap(), px + SDL_static_cast(Sint32, offsetX * scale), py + SDL_static_cast(Sint32, offsetY * scale), scaledSize, GAME_MAP_WIDTH, GAME_MAP_HEIGHT);
	}
	
	pw += px;
	ph += py;
	for(std::vector<StaticText*>::iterator it = m_staticTexts.begin(); it != m_staticTexts.end();)
	{
		StaticText* staticText = (*it);
		const Position& position = staticText->getPosition();
		Sint32 offsetZ = (SDL_static_cast(Sint32, position.z) - z);
		Sint32 screenx = ((Position::getOffsetX(position, m_centerPosition) + (MAP_WIDTH_OFFSET - 2) + offsetZ) * 32) + offsetX;
		Sint32 screeny = ((Position::getOffsetY(position, m_centerPosition) + (MAP_HEIGHT_OFFSET - 2) + offsetZ) * 32) + offsetY;
		screenx = SDL_static_cast(Sint32, screenx * scale) + px + fixedSize;
		screeny = SDL_static_cast(Sint32, screeny * scale) + py;
		staticText->render(screenx, screeny, px, py, pw, ph);
		if(staticText->canBeDeleted())
		{
			delete staticText;
			it = m_staticTexts.erase(it);
		}
		else
			++it;
	}
	for(std::vector<AnimatedText*>::iterator it = m_animatedTexts.begin(); it != m_animatedTexts.end();)
	{
		AnimatedText* animatedText = (*it);
		if(animatedText->canBeDeleted())
		{
			delete animatedText;
			it = m_animatedTexts.erase(it);
			continue;
		}

		const Position& position = animatedText->getPosition();
		Sint32 offsetZ = (SDL_static_cast(Sint32, position.z) - z);
		Sint32 screenx = ((Position::getOffsetX(position, m_centerPosition) + (MAP_WIDTH_OFFSET - 2) + offsetZ) * 32) + offsetX;
		Sint32 screeny = ((Position::getOffsetY(position, m_centerPosition) + (MAP_HEIGHT_OFFSET - 2) + offsetZ) * 32) + offsetY;
		screenx = SDL_static_cast(Sint32, screenx * scale) + px + fixedSize;
		screeny = SDL_static_cast(Sint32, screeny * scale) + py;
		Tile* tile = getTile(position);
		animatedText->render(screenx, screeny, scale, (tile ? tile->calculateElevation() : 0), px, py, pw, ph);
		++it;
	}
	m_onscreenMessages[ONSCREEN_MESSAGE_BOTTOM].render(px, py, pw, ph);
	m_onscreenMessages[ONSCREEN_MESSAGE_CENTER_LOW].render(px, py, pw, ph);
	m_onscreenMessages[ONSCREEN_MESSAGE_CENTER_HIGH].render(px, py, pw, ph);
	m_onscreenMessages[ONSCREEN_MESSAGE_TOP].render(px, py, pw, ph);

	UTIL_refreshBattleWindow();
}

void Map::addOnscreenText(OnscreenMessages position, MessageMode mode, const std::string& text, size_t timedLength)
{
	m_onscreenMessages[position].addMessage(mode, text, (timedLength == std::string::npos ? text.length() : timedLength));
}

void Map::addAnimatedText(const Position& position, Uint8 color, const std::string& text)
{
	// Each number is shown on its own, as in the original 7.72 client: numbers on the same square are
	// neither added up nor moved apart
	if(g_engine.hasShowTextualEffects())
		m_animatedTexts.push_back(new AnimatedText(position, color, text));
}

void Map::addStaticText(const Position& position, const std::string& name, MessageMode mode, const std::string& text)
{
	for(std::vector<StaticText*>::iterator it = m_staticTexts.begin(), end = m_staticTexts.end(); it != end; ++it)
	{
		StaticText* staticText = (*it);
		if(staticText->getMode() == mode && staticText->getPosition() == position && staticText->getName() == name)
		{
			staticText->addMessage(name, mode, text);
			return;
		}
	}

	StaticText* newStaticText = new StaticText(position);
	newStaticText->addMessage(name, mode, text);
	m_staticTexts.push_back(newStaticText);
}

void Map::changeMap(Direction direction)
{
	switch(direction)
	{
		case DIRECTION_NORTH:
		{
			Sint32 z = 0;
			do
			{
				Sint32 x = 0;
				do
				{
					Tile* tile = m_tiles[z][GAME_MAP_HEIGHT - 1][x];
					delete tile;
				} while(++x < GAME_MAP_WIDTH);

				Sint32 y = GAME_MAP_HEIGHT - 2;
				do
				{
					x = 0;
					do
					{
						m_tiles[z][y + 1][x] = m_tiles[z][y][x];
					} while(++x < GAME_MAP_WIDTH);
				} while(--y >= 0);

				x = 0;
				do
				{
					//Reset the tiles that we get later
					m_tiles[z][0][x] = NULL;
				} while(++x < GAME_MAP_WIDTH);
			} while(++z <= GAME_MAP_FLOORS);
		}
		break;
		case DIRECTION_EAST:
		{
			Sint32 z = 0;
			do
			{
				Sint32 y = 0;
				do
				{
					Tile* tile = m_tiles[z][y][0];
					delete tile;
				} while(++y < GAME_MAP_HEIGHT);

				y = 0;
				do
				{
					Sint32 x = 0;
					do
					{
						m_tiles[z][y][x] = m_tiles[z][y][x + 1];
					} while(++x < GAME_MAP_WIDTH - 1);
				} while(++y < GAME_MAP_HEIGHT);

				y = 0;
				do
				{
					//Reset the tiles that we get later
					m_tiles[z][y][GAME_MAP_WIDTH - 1] = NULL;
				} while(++y < GAME_MAP_HEIGHT);
			} while(++z <= GAME_MAP_FLOORS);
		}
		break;
		case DIRECTION_SOUTH:
		{
			Sint32 z = 0;
			do
			{
				Sint32 x = 0;
				do
				{
					Tile* tile = m_tiles[z][0][x];
					delete tile;
				} while(++x < GAME_MAP_WIDTH);

				Sint32 y = 0;
				do
				{
					x = 0;
					do
					{
						m_tiles[z][y][x] = m_tiles[z][y + 1][x];
					} while(++x < GAME_MAP_WIDTH);
				} while(++y < GAME_MAP_HEIGHT - 1);

				x = 0;
				do
				{
					//Reset the tiles that we get later
					m_tiles[z][GAME_MAP_HEIGHT - 1][x] = NULL;
				} while(++x < GAME_MAP_WIDTH);
			} while(++z <= GAME_MAP_FLOORS);
		}
		break;
		case DIRECTION_WEST:
		{
			Sint32 z = 0;
			do
			{
				Sint32 y = 0;
				do
				{
					Tile* tile = m_tiles[z][y][GAME_MAP_WIDTH - 1];
					delete tile;
				} while(++y < GAME_MAP_HEIGHT);

				y = 0;
				do
				{
					Sint32 x = GAME_MAP_WIDTH - 2;
					do
					{
						m_tiles[z][y][x + 1] = m_tiles[z][y][x];
					} while(--x >= 0);
				} while(++y < GAME_MAP_HEIGHT);

				y = 0;
				do
				{
					//Reset the tiles that we get later
					m_tiles[z][y][0] = NULL;
				} while(++y < GAME_MAP_HEIGHT);
			} while(++z <= GAME_MAP_FLOORS);
		}
		break;
		default:
		{
			Sint32 z = 0;
			do
			{
				std::vector<DistanceEffect*>& distanceEffects = m_distanceEffects[z];
				for(std::vector<DistanceEffect*>::iterator it = distanceEffects.begin(), end = distanceEffects.end(); it != end; ++it)
					delete (*it);

				distanceEffects.clear();
				Sint32 y = 0;
				do
				{
					Sint32 x = 0;
					do
					{
						Tile*& tile = m_tiles[z][y][x];
						delete tile; tile = NULL;
					} while(++x < GAME_MAP_WIDTH);
				} while(++y < GAME_MAP_HEIGHT);
			} while(++z <= GAME_MAP_FLOORS);
		}
		break;
	}
}

void Map::checkMagicEffects()
{
	if(g_frameTime == m_magicEffectsTime)
		return;

	m_magicEffectsTime = g_frameTime;
	std::vector<Effect*> removeEffects; removeEffects.reserve(EFFECT_MAX_INGAME_EFFECTS);
	for(std::vector<Effect*>::iterator it = Effect::effects.begin(), end = Effect::effects.end(); it != end; ++it)
	{
		Effect* effect = (*it);
		if(!effect->isDelayed() && effect->canBeDeleted())
			removeEffects.push_back(effect);
	}

	for(std::vector<Effect*>::iterator it = removeEffects.begin(), end = removeEffects.end(); it != end; ++it)
	{
		Effect* effect = (*it);
		Tile* tile = getTile(effect->getPos());
		if(tile)
			tile->removeMagicEffect(effect);
		else
			delete effect;
	}
}

void Map::checkDistanceEffects()
{
	if(g_frameTime == m_distanceEffectsTime)
		return;

	m_distanceEffectsTime = g_frameTime;
	Sint32 z = 0;
	do
	{
		std::vector<DistanceEffect*>& distanceEffects = m_distanceEffects[z];
		for(std::vector<DistanceEffect*>::iterator it = distanceEffects.begin(); it != distanceEffects.end();)
		{
			DistanceEffect* distanceEffect = (*it);
			if(!distanceEffect->isDelayed() && distanceEffect->getFlightProgress() > 1.f)
			{
				delete distanceEffect;
				it = distanceEffects.erase(it);
			}
			else
				++it;
		}
	} while(++z <= GAME_MAP_FLOORS);
}

void Map::addDistanceEffect(DistanceEffect* distanceEffect, Uint8 posZ)
{
	if(!distanceEffect)
		return;

	if(posZ > GAME_MAP_FLOORS)
	{
		delete distanceEffect;
		return;
	}
	m_distanceEffects[posZ].push_back(distanceEffect);
}

void Map::removeMagicEffects(Uint8 posZ)
{
	std::vector<DistanceEffect*>& distanceEffects = m_distanceEffects[posZ];
	for(std::vector<DistanceEffect*>::iterator it = distanceEffects.begin(), end = distanceEffects.end(); it != end; ++it)
		delete (*it);

	distanceEffects.clear();
}

void Map::removeMagicEffects(const Position& position, Uint16 effectId)
{
	//QT Client have a bug that it doesn't register properly first created magic effect so it is registered with id 0
	//that's why in some cases this function might produce different results but I don't want to reproduce this bug
	Tile* tile = getTile(position);
	if(tile)
		tile->removeMagicEffects(effectId);
	
	std::vector<DistanceEffect*>& distanceEffects = m_distanceEffects[position.z];
	for(std::vector<DistanceEffect*>::iterator it = distanceEffects.begin(); it != distanceEffects.end();)
	{
		if((*it)->getFromPos() == position && (*it)->getID() == effectId)
		{
			delete (*it);
			it = distanceEffects.erase(it);
		}
		else
			++it;
	}
}

PathFind Map::findPath(std::vector<Direction>& directions, const Position& startPos, const Position& endPos, bool mustReach, bool* stopsBeside)
{
	directions.clear();
	if(stopsBeside)
		*stopsBeside = false;

	if(startPos == endPos)
		return PathFind_ReturnSamePosition;
	
	if(startPos.z < endPos.z)
		return PathFind_ReturnFirstGoDownStairs;
	else if(startPos.z > endPos.z)
		return PathFind_ReturnFirstGoUpStairs;

	// A walk that doesn't have to reach its square (a minimap click) isn't refused here: like the
	// original, its route ends beside a blocked destination (see below)
	if(mustReach)
	{
		Tile* endTile = getTile(endPos);
		if(endTile)
		{
			if(!endTile->isWalkable())
				return PathFind_ReturnImpossible;
		}
		else
		{
			if(g_automap.getSpeed(endPos) == 0)
				return PathFind_ReturnImpossible;
		}
	}

	const Sint32 endX = SDL_static_cast(Sint32, endPos.x) - SDL_static_cast(Sint32, startPos.x);
	const Sint32 endY = SDL_static_cast(Sint32, endPos.y) - SDL_static_cast(Sint32, startPos.y);
	if(std::abs(endX) > PATHFIND_MAX_DISTANCE || std::abs(endY) > PATHFIND_MAX_DISTANCE)
		return PathFind_ReturnTooFar;

	// A square beside the start (not diagonally) is stepped to without a search
	if(std::abs(endX) + std::abs(endY) == 1)
	{
		directions.push_back(getStepDirection(endX, endY));
		return PathFind_ReturnSuccessfull;
	}

	// The route search of the original 7.72 client. Every square within 110 of the start gets a cost,
	// its ground speed (at most 250), or is blocked. Squares in view come from the map: blocked when
	// not walkable, when a creature stands there or when an item keeps routes off it (a field, for
	// example); the others come from the automap (squares never seen cost 250). The search runs
	// backwards, from the destination to the start, always going on from the queued square with the
	// lowest estimate. Stepping onto a square costs its cost, three times that diagonally, as on the
	// server; the estimate adds the cheapest square's cost for every square between it and the start.
	static std::vector<PathNode> nodes(PATHFIND_GRID_SIZE * PATHFIND_GRID_SIZE);
	const Sint32 radius = PATHFIND_GRID_RADIUS;
	auto nodeIndex = [radius](Sint32 x, Sint32 y) -> Sint32 {return ((y + radius) * PATHFIND_GRID_SIZE) + (x + radius);};

	Position pos = startPos;
	Sint32 minCost = SDL_MAX_SINT32;
	for(Sint32 y = -radius; y <= radius; ++y)
	{
		for(Sint32 x = -radius; x <= radius; ++x)
		{
			PathNode& node = nodes[nodeIndex(x, y)];
			node.x = x;
			node.y = y;
			node.g = SDL_MAX_SINT32;
			node.f = SDL_MAX_SINT32;
			node.parent = -1;
			node.next = -1;
			node.open = false;
			if(std::abs(x) == radius || std::abs(y) == radius)
			{
				node.blocked = true;
				node.cost = 255;
				continue;
			}

			pos.x = SDL_static_cast(Uint16, SDL_static_cast(Sint32, startPos.x) + x);
			pos.y = SDL_static_cast(Uint16, SDL_static_cast(Sint32, startPos.y) + y);
			Tile* tile = getTile(pos);
			if(tile)
			{
				node.blocked = (!tile->isWalkable() || tile->getTopCreature() || !tile->isPathable());
				node.cost = (node.blocked ? 255 : UTIL_min<Sint32>(250, SDL_static_cast(Sint32, tile->getGroundSpeed())));
			}
			else
			{
				Sint32 speed = SDL_static_cast(Sint32, g_automap.getSpeed(pos));
				node.blocked = (speed == 0);
				node.cost = (node.blocked ? 255 : UTIL_min<Sint32>(250, speed));
			}
			minCost = UTIL_min<Sint32>(minCost, node.cost);
		}
	}

	const Sint32 startIndex = nodeIndex(0, 0);
	const Sint32 endIndex = nodeIndex(endX, endY);
	nodes[endIndex].g = 0;
	nodes[endIndex].open = true;
	Sint32 openHead = endIndex;
	while(openHead != -1)
	{
		const Sint32 currentIndex = openHead;
		PathNode& current = nodes[currentIndex];
		openHead = current.next;
		current.open = false;

		// Nothing left in the queue can make the route from the start any cheaper
		const Sint32 base = current.g + current.cost;
		if(nodes[startIndex].g <= base)
			break;

		for(Sint32 dx = -1; dx <= 1; ++dx)
		{
			for(Sint32 dy = -1; dy <= 1; ++dy)
			{
				if(dx == 0 && dy == 0)
					continue;

				const Sint32 neighborIndex = nodeIndex(current.x + dx, current.y + dy);
				PathNode& neighbor = nodes[neighborIndex];
				const Sint32 g = ((dx != 0 && dy != 0) ? base + (current.cost * 2) : base);
				if(g >= neighbor.g)
					continue;

				neighbor.g = g;
				neighbor.parent = currentIndex;
				if(neighborIndex == startIndex || neighbor.blocked)
					continue;

				// Queued again with its new estimate. The original unlinked a square already taken
				// from the queue as if it were still in it, which could break the queue; here such a
				// square is simply queued again.
				if(neighbor.open)
				{
					if(openHead == neighborIndex)
						openHead = neighbor.next;
					else
					{
						Sint32 it = openHead;
						while(nodes[it].next != neighborIndex)
							it = nodes[it].next;

						nodes[it].next = neighbor.next;
					}
				}

				neighbor.f = ((std::abs(neighbor.x) + std::abs(neighbor.y) - 1) * minCost) + neighbor.cost + g;
				if(openHead == -1 || neighbor.f <= nodes[openHead].f)
				{
					neighbor.next = openHead;
					openHead = neighborIndex;
				}
				else
				{
					Sint32 it = openHead;
					while(nodes[it].next != -1 && nodes[nodes[it].next].f < neighbor.f)
						it = nodes[it].next;

					neighbor.next = nodes[it].next;
					nodes[it].next = neighborIndex;
				}
				neighbor.open = true;
			}
		}
	}
	if(nodes[startIndex].g == SDL_MAX_SINT32)
		return PathFind_ReturnNoWay;

	// The route goes from the start along each square's next square towards the destination. We can
	// only send the squares we know, and only an unbroken stretch of them from the start: auto-walk
	// re-paths from the end of the known stretch once more of the map is known (a route can lead
	// through unexplored ground that is only guessed from the automap). Directions are stored last
	// step first.
	std::vector<Direction> route;
	bool beside = false;
	Sint32 currentIndex = startIndex;
	while(nodes[currentIndex].parent != -1 && route.size() < nodes.size())
	{
		const PathNode& from = nodes[currentIndex];
		const PathNode& to = nodes[from.parent];
		pos.x = SDL_static_cast(Uint16, SDL_static_cast(Sint32, startPos.x) + to.x);
		pos.y = SDL_static_cast(Uint16, SDL_static_cast(Sint32, startPos.y) + to.y);
		if(!getTile(pos))
			break;

		// As in the original, a walk that doesn't have to reach its square stops beside it when the
		// square is blocked: a wall, or a creature on it now or when it was last seen
		if(!mustReach && from.parent == endIndex && to.blocked)
		{
			beside = true;
			break;
		}

		route.push_back(getStepDirection(to.x - from.x, to.y - from.y));
		currentIndex = from.parent;
	}
	if(stopsBeside)
		*stopsBeside = beside;

	// Already beside it: nothing to do, and like the original no message
	if(beside && route.empty())
		return PathFind_ReturnSamePosition;

	directions.assign(route.rbegin(), route.rend());
	return PathFind_ReturnSuccessfull;
}

bool Map::findScreenCell(Sint32 x, Sint32 y, iRect& gameWindow, Sint32 scaledSize, float scale, Sint32& cellX, Sint32& cellY)
{
	if(!m_localCreature) //If somehow we don't have localcreature avoid crashing
		return false;

	//The cell of the drawn grid (and of the light map) under the point, on the grid shifted by the
	//local creature's walk offset as in findTile
	Sint32 relX = x - gameWindow.x1 + SDL_static_cast(Sint32, m_localCreature->getOffsetX(true) * scale);
	Sint32 relY = y - gameWindow.y1 + SDL_static_cast(Sint32, m_localCreature->getOffsetY(true) * scale);
	cellX = (relX >= 0 ? relX / scaledSize : (relX - scaledSize + 1) / scaledSize) + 1;
	cellY = (relY >= 0 ? relY / scaledSize : (relY - scaledSize + 1) / scaledSize) + 1;
	return (SDL_static_cast(Uint32, cellX) < GAME_MAP_WIDTH && SDL_static_cast(Uint32, cellY) < GAME_MAP_HEIGHT);
}

Tile* Map::findTile(Sint32 x, Sint32 y, iRect& gameWindow, Sint32 scaledSize, float scale, Creature*& topCreature, bool multifloor)
{
	Tile* bestPossibleTile = NULL;
	if(!m_localCreature) //If somehow we don't have localcreature avoid crashing
		return bestPossibleTile;

	Sint32 xOffset = SDL_static_cast(Sint32, m_localCreature->getOffsetX(true) * scale);
	Sint32 yOffset = SDL_static_cast(Sint32, m_localCreature->getOffsetY(true) * scale);

	Sint32 firstVisibleFloor;
	Sint32 lastVisibleFloor;
	if(multifloor)
	{
		firstVisibleFloor = m_cachedLastVisibleFloor;
		lastVisibleFloor = m_cachedFirstVisibleFloor;
	}
	else
	{
		firstVisibleFloor = SDL_static_cast(Sint32, m_centerPosition.z);
		lastVisibleFloor = SDL_static_cast(Sint32, m_centerPosition.z);
	}
	topCreature = NULL;

	// While the local creature steps the map is drawn shifted by its walk offset, so find the tile
	// on the shifted grid, as the rect checks below do. Going by the unshifted grid often picked a
	// tile whose rect doesn't hold the point, so nothing was found mid-step: a drag started while
	// walking never began and its release went through as a plain click on the destination.
	// Floored, as the shifted position can be just left of or above the window.
	Sint32 relX = x - gameWindow.x1 + xOffset;
	Sint32 relY = y - gameWindow.y1 + yOffset;
	Sint32 posX = (relX >= 0 ? relX / scaledSize : (relX - scaledSize + 1) / scaledSize) + 1;
	Sint32 posY = (relY >= 0 ? relY / scaledSize : (relY - scaledSize + 1) / scaledSize) + 1;
	Sint32 z = lastVisibleFloor;
	do
	{
		if(!topCreature)
		{
			for(Sint32 y2 = 1; y2 >= -1; --y2)
			{
				for(Sint32 x2 = 1; x2 >= -1; --x2)
				{
					Sint32 indexX = posX + x2;
					Sint32 indexY = posY + y2;
					if(SDL_static_cast(Uint32, indexX) < GAME_MAP_WIDTH && SDL_static_cast(Uint32, indexY) < GAME_MAP_HEIGHT)
					{
						Tile* tile = m_tiles[z][indexY][indexX];
						if(tile)
						{
							Sint32 elevationSize = SDL_static_cast(Sint32, tile->getTileElevation() * scale);
							iRect irect = iRect(gameWindow.x1 + ((indexX - 1) * scaledSize) - elevationSize - xOffset, gameWindow.y1 + ((indexY - 1) * scaledSize) - elevationSize - yOffset, scaledSize + elevationSize, scaledSize + elevationSize);
							topCreature = tile->getTopCreature(x, y, irect, scale);
							if(topCreature)
								goto Search_for_Tile;
						}
					}
				}
			}
		}

		Search_for_Tile:
		Sint32 indexX = posX;
		Sint32 indexY = posY;
		if(SDL_static_cast(Uint32, indexX) < GAME_MAP_WIDTH && SDL_static_cast(Uint32, indexY) < GAME_MAP_HEIGHT)
		{
			Tile* tile = m_tiles[z][indexY][indexX];
			if(tile)
			{
				iRect irect = iRect(gameWindow.x1 + ((indexX - 1) * scaledSize) - xOffset, gameWindow.y1 + ((indexY - 1) * scaledSize) - yOffset, scaledSize, scaledSize);
				if(irect.isPointInside(x, y))
				{
					if(tile->isLookingPossible())
					{
						//When we don't have ground or a wall let's see if we can get another tile
						bestPossibleTile = tile;
						if(tile->hasground() || tile->hasBottomItem())
							return bestPossibleTile;
					}
				}
			}
		}
	} while(++z <= firstVisibleFloor);
	return bestPossibleTile;
}

void Map::resetCreatures()
{
	for(knownCreatures::iterator it = m_knownCreatures.begin(), end = m_knownCreatures.end(); it != end; ++it)
		delete it->second;

	m_knownCreatures.clear();
	UTIL_resetBattleCreatures();
}

void Map::addCreatureById(Uint32 creatureId, Creature* creature)
{
	removeCreatureById(creatureId);//Make sure we don't get any memory leak
	m_knownCreatures[creatureId] = creature;
	UTIL_addBattleCreature(SDL_reinterpret_cast(void*, creature));
}

void Map::removeCreatureById(Uint32 creatureId)
{
	knownCreatures::iterator it = m_knownCreatures.find(creatureId);
	if(it != m_knownCreatures.end())
	{
		UTIL_removeBattleCreature(SDL_reinterpret_cast(void*, it->second));
		delete it->second;
		m_knownCreatures.erase(it);
	}
}

Creature* Map::getCreatureById(Uint32 creatureId)
{
	knownCreatures::iterator it = m_knownCreatures.find(creatureId);
	if(it != m_knownCreatures.end())
		return it->second;
	else
		return NULL;
}

void Map::setCentralPosition(Position pos)
{
	if(m_centerPosition == pos)
		return;

	m_centerPosition = pos;
}

void Map::updateCacheMap()
{
	Sint32 posZ = SDL_static_cast(Sint32, m_centerPosition.z);
	if(posZ > GAME_PLAYER_FLOOR)
		m_cachedLastVisibleFloor = posZ + GAME_MAP_AWARERANGE;
	else
		m_cachedLastVisibleFloor = GAME_PLAYER_FLOOR;

	Sint32 firstFloor = 0;
	if(posZ > GAME_PLAYER_FLOOR)
		firstFloor = UTIL_max<Sint32>(posZ - GAME_MAP_AWARERANGE, GAME_PLAYER_FLOOR + 1);

	for(Sint32 x = -1; x <= 1 && firstFloor < posZ; ++x)
	{
		for(Sint32 y = -1; y <= 1 && firstFloor < posZ; ++y)
		{
			Position pos(SDL_static_cast(Uint16, SDL_static_cast(Sint32, m_centerPosition.x) + x), SDL_static_cast(Uint16, SDL_static_cast(Sint32, m_centerPosition.y) + y), m_centerPosition.z);

			bool isLookPossible = false;
			Tile* tile = getTile(pos);
			if(tile && tile->isLookPossible())
				isLookPossible = true;

			if(((x | y) == 0) || ((std::abs(x) != std::abs(y)) && isLookPossible))
			{
				Position upperPos = pos;
				Position coveredPos = pos;
				while(coveredPos.coveredUp() && upperPos.up() && upperPos.z >= firstFloor)
				{
					//Check tile physically above
					tile = getTile(upperPos);
					if(tile && tile->limitsFloorsView(!isLookPossible))
					{
						firstFloor = upperPos.z + 1;
						break;
					}

					//Check tile geometrically above
					tile = getTile(coveredPos);
					if(tile && tile->limitsFloorsView(isLookPossible))
					{
						firstFloor = coveredPos.z + 1;
						break;
					}
				}
			}
		}
	}

	m_cachedLastVisibleFloor = UTIL_max<Sint32>(0, UTIL_min<Sint32>(GAME_MAP_FLOORS, m_cachedLastVisibleFloor));
	m_cachedFirstVisibleFloor = UTIL_max<Sint32>(0, UTIL_min<Sint32>(GAME_MAP_FLOORS, firstFloor));
	m_needUpdateCache = false;
	Sint32 y = 0;
	do
	{
		Sint32 x = 0;
		do
		{
			bool haveFirstVisibleGround = false;
			bool haveFirstGrounds = false;
			bool haveFirstFullGrounds = false;
			Sint32 z = m_cachedFirstVisibleFloor;
			do
			{
				Tile* tile = m_tiles[z][y][x];
				if(tile)
				{
					if(!haveFirstVisibleGround && tile->limitsFloorsView(false))
					{
						m_cachedFirstVisibleGround[y][x] = z;
						haveFirstVisibleGround = true;
					}
					if(!haveFirstGrounds && tile->hasground())
					{
						m_cachedFirstGrounds[y][x] = z;
						haveFirstGrounds = true;
					}
					if(!haveFirstFullGrounds && tile->isFullground())
					{
						m_cachedFirstFullGrounds[y][x] = z;
						haveFirstFullGrounds = true;
					}
				}
			} while(++z < m_cachedLastVisibleFloor);

			if(!haveFirstVisibleGround)
				m_cachedFirstVisibleGround[y][x] = m_cachedLastVisibleFloor;

			if(!haveFirstGrounds)
				m_cachedFirstGrounds[y][x] = m_cachedLastVisibleFloor;

			if(!haveFirstFullGrounds)
				m_cachedFirstFullGrounds[y][x] = m_cachedLastVisibleFloor;
		} while(++x < GAME_MAP_WIDTH);
	} while(++y < GAME_MAP_HEIGHT);
}
