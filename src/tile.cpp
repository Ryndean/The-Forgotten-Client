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

#include "tile.h"
#include "item.h"
#include "creature.h"
#include "effect.h"
#include "thingManager.h"
#include "map.h"

extern Map g_map;

// The tile with a lying corpse that Tile::render is drawing right now, from the moment the corpse
// is on screen until the tile is done; NULL otherwise. See Tile::renderAboveGround.
static Tile* s_lyingCorpseTile = NULL;

Tile::~Tile()
{
	for(std::vector<Creature*>::iterator it = m_walkCreatures.begin(), end = m_walkCreatures.end(); it != end; ++it)
		(*it)->resetDrawnTile();
	
	m_walkCreatures.clear();
	reset();
}

void Tile::reset()
{
	for(std::vector<Effect*>::iterator it = m_effects.begin(), end = m_effects.end(); it != end; ++it)
		delete (*it);

	for(std::vector<Item*>::iterator it = m_topItems.begin(), end = m_topItems.end(); it != end; ++it)
		delete (*it);

	for(std::vector<Item*>::iterator it = m_downItems.begin(), end = m_downItems.end(); it != end; ++it)
		delete (*it);

	if(m_ground)
	{
		delete m_ground;
		m_ground = NULL;
	}

	m_topItems.clear();
	m_downItems.clear();
	m_creatures.clear();
	m_effects.clear();
}

Sint32 Tile::calculateElevation()
{
	// Same rules as render(), which only fills m_tileElevation when the tile is drawn - so a tile
	// rebuilt by a map packet would report 0 to movement prediction until its first frame
	Sint32 elevation = 0;
	if(m_ground && m_ground->hasElevation())
		elevation = UTIL_min<Sint32>(ITEM_MAX_ELEVATION, elevation + m_ground->getElevation());

	for(Item* item : m_topItems)
	{
		if(item->getTopOrder() != 3 && item->hasElevation())
			elevation = UTIL_min<Sint32>(ITEM_MAX_ELEVATION, elevation + item->getElevation());
	}

	for(Item* item : m_downItems)
	{
		if(item->hasElevation())
			elevation = UTIL_min<Sint32>(ITEM_MAX_ELEVATION, elevation + item->getElevation());
	}
	return elevation;
}

void Tile::render(Sint32 posX, Sint32 posY, bool visible_tile)
{
	Sint32 displacedItems = 0;
	m_tileElevation = 0;
	if(m_ground)
	{
		if(visible_tile)
			m_ground->render(posX, posY, visible_tile);

		if(m_ground->hasElevation() && m_tileElevation < ITEM_MAX_ELEVATION)
		{
			m_tileElevation = UTIL_min<Sint32>(ITEM_MAX_ELEVATION, m_tileElevation + m_ground->getElevation());
			visible_tile = true; //Make sure we get drawing everything
		}
	}

	for(std::vector<Item*>::iterator it = m_topItems.begin(), end = m_topItems.end(); it != end; ++it)
	{
		Item* item = (*it);
		if(item->getTopOrder() != 3)
		{
			item->render(posX - m_tileElevation, posY - m_tileElevation, visible_tile);
			if(item->hasElevation() && displacedItems < ITEM_MAX_ELEVATION)
			{
				m_tileElevation = UTIL_min<Sint32>(ITEM_MAX_ELEVATION, m_tileElevation + item->getElevation());
				visible_tile = true; //Make sure we get drawing everything
			}
		}
	}

	for(std::vector<Item*>::reverse_iterator it = m_downItems.rbegin(), end = m_downItems.rend(); it != end; ++it)
	{
		Item* item = (*it);
		item->render(posX - m_tileElevation, posY - m_tileElevation, visible_tile);
		if(item->hasElevation() && displacedItems < ITEM_MAX_ELEVATION)
		{
			m_tileElevation = UTIL_min<Sint32>(ITEM_MAX_ELEVATION, m_tileElevation + item->getElevation());
			visible_tile = true; //Make sure we get drawing everything
		}
	}

	// A lying corpse's sprite reaches over the tiles north and west of this one, where it lies on
	// the ground under whoever stands there. Those tiles were drawn before the corpse, so draw their
	// creatures again over it. This has to come before this tile's own creatures: someone standing
	// on the corpse is in front of the ones north and west of it. (Map::render used to do this after
	// the whole tile, which put those creatures on top of the one standing on the corpse.)
	if(m_lyingCorpses)
	{
		s_lyingCorpseTile = this;
		reRenderLyingCorpseNeighbours(posX, posY, true);
	}

	// An open door's leaf stands behind the creatures in the doorway, only its frame goes over them
	for(std::vector<Item*>::iterator it = m_topItems.begin(), end = m_topItems.end(); it != end; ++it)
	{
		Item* item = (*it);
		if(item->getTopOrder() == 3)
			item->renderOnTop(posX, posY, false);
	}

	posX -= m_tileElevation;
	posY -= m_tileElevation;
	for(std::vector<Creature*>::reverse_iterator it = m_creatures.rbegin(), end = m_creatures.rend(); it != end; ++it)
	{
		Creature* creature = (*it);
		if(!creature->isWalkingCheck())
			creature->render(posX, posY);
	}

	for(std::vector<Creature*>::iterator it = m_walkCreatures.begin(), end = m_walkCreatures.end(); it != end; ++it)
	{
		Creature* creature = (*it);
		if(creature->isWalkingCheck())
		{
			creature->render(posX - creature->getWalkOffsetX(), posY - creature->getWalkOffsetY());
			renderStepCover(creature, posX + m_tileElevation, posY + m_tileElevation);
		}
	}

	for(std::vector<Effect*>::iterator it = m_effects.begin(); it != m_effects.end();)
	{
		Effect* effect = (*it);
		if(effect->isDelayed())
		{
			++it;
			continue;
		}
		
		if(effect->canBeDeleted())
		{
			delete effect;
			it = m_effects.erase(it);
		}
		else
		{
			// Drawn with its own tile, over the creatures here, as the old (7.x) clients do: tiles
			// drawn later (south and east) cover it, e.g. a wall south of the player hides the
			// effect's lower part just as it hides the player's feet
			effect->render(posX, posY);
			++it;
		}
	}

	for(std::vector<Item*>::iterator it = m_topItems.begin(), end = m_topItems.end(); it != end; ++it)
	{
		Item* item = (*it);
		if(item->getTopOrder() == 3)
			item->renderOnTop(posX + m_tileElevation, posY + m_tileElevation, true, visible_tile);
	}
	s_lyingCorpseTile = NULL;
}

void Tile::reRenderLyingCorpseNeighbours(Sint32 posX, Sint32 posY, bool stepCover)
{
	// Draws again, over this tile's lying corpse, the creatures the corpse lies under: those of the
	// tiles north-west, north and west of this one. posX/posY is this tile's screen position without
	// elevation.
	const Position northWest(SDL_static_cast(Uint16, m_position.x - 1), SDL_static_cast(Uint16, m_position.y - 1), m_position.z);
	const Position north(m_position.x, SDL_static_cast(Uint16, m_position.y - 1), m_position.z);
	const Position west(SDL_static_cast(Uint16, m_position.x - 1), m_position.y, m_position.z);

	Tile* tile = g_map.getTile(northWest);
	if(tile)
		tile->reRenderTile(posX - 32, posY - 32, stepCover);

	// A walking creature is kept on the later tile of its step. One walking between the north-west
	// tile and the tile two west of this one is kept on that tile, and one walking between the north
	// tile and the north-east tile on the north-east one. Neither of those is drawn again here, so
	// the corpse covered such a walker until it landed: draw those walkers again too.
	tile = g_map.getTile(Position(SDL_static_cast(Uint16, m_position.x - 2), m_position.y, m_position.z));
	if(tile)
		tile->reRenderStepWalkers(northWest, posX - 64, posY);

	tile = g_map.getTile(north);
	if(tile)
		tile->reRenderTile(posX, posY - 32, stepCover);

	tile = g_map.getTile(Position(SDL_static_cast(Uint16, m_position.x + 1), SDL_static_cast(Uint16, m_position.y - 1), m_position.z));
	if(tile)
		tile->reRenderStepWalkers(north, posX + 32, posY - 32);

	tile = g_map.getTile(west);
	if(tile)
		tile->reRenderTile(posX - 32, posY, stepCover);
}

void Tile::reRenderStepWalkers(const Position& otherPos, Sint32 posX, Sint32 posY)
{
	// Draws again the creatures kept on this tile whose step starts or ends on otherPos (see
	// reRenderLyingCorpseNeighbours). As when they were first drawn, the always-on-top items of the
	// tile a walker is nearer to go over it, and this tile's go over all of its creatures. posX/posY
	// is this tile's screen position without elevation.
	bool drawn = false;
	for(std::vector<Creature*>::iterator it = m_walkCreatures.begin(), end = m_walkCreatures.end(); it != end; ++it)
	{
		Creature* creature = (*it);
		if(!creature->isWalkingCheck() || (creature->getStepFromPosition() != otherPos && creature->getStepToPosition() != otherPos))
			continue;

		creature->render(posX - m_tileElevation - creature->getWalkOffsetX(), posY - m_tileElevation - creature->getWalkOffsetY());
		drawn = true;

		const Position& stepPos = (creature->getWalkedPixels() < 16 ? creature->getStepFromPosition() : creature->getStepToPosition());
		if(stepPos == otherPos)
		{
			Tile* otherTile = g_map.getTile(otherPos);
			if(otherTile)
			{
				otherTile->renderTopItems(posX + (SDL_static_cast(Sint32, otherPos.x) - SDL_static_cast(Sint32, m_position.x)) * 32,
					posY + (SDL_static_cast(Sint32, otherPos.y) - SDL_static_cast(Sint32, m_position.y)) * 32);
			}
		}
	}

	if(drawn)
		renderTopItems(posX, posY);
}

void Tile::renderTopItems(Sint32 posX, Sint32 posY)
{
	// The part of the always-on-top items that goes over creatures (an open door's frame, not its leaf)
	for(std::vector<Item*>::iterator it = m_topItems.begin(), end = m_topItems.end(); it != end; ++it)
	{
		Item* item = (*it);
		if(item->getTopOrder() == 3)
			item->renderOnTop(posX, posY, true);
	}
}

bool Tile::renderAboveGround(Sint32 posX, Sint32 posY, bool westCreature)
{
	// What render() draws above the ground, in the same order and at the same elevations, without
	// changing anything (renderStepCover draws a tile again over a creature drawn later in the
	// frame). Returns whether anything was drawn. The ground and its borders lie flat, under
	// everything, and aren't drawn again - except those bigger than a tile, such as the 2x2 mountain
	// grounds: they reach over the tile west of them like a wall, so they cover what that tile drew,
	// and leaving them out let mountain pieces pop over them
	bool drawn = false;
	Sint32 elevation = 0;

	// A lying corpse is no wall: it lies on the ground under the creatures around it. Two cases
	// where this tile's items are therefore left out and only what stands on them is drawn again:
	// - This tile has a lying corpse and the creature being covered belongs to the tile just west
	//   of it (westCreature). That creature is drawn over everything this tile draws before its own
	//   creatures (reRenderLyingCorpseNeighbours), so walking north or south beside the corpse must
	//   not put the corpse's left part over it.
	// - This tile is one of the three north of a lying-corpse tile that is being drawn right now.
	//   Its items lie under that corpse, and drawing them again would put them on top of it.
	bool items = true;
	if(m_lyingCorpses && westCreature)
		items = false;
	else if(s_lyingCorpseTile)
	{
		const Position& corpsePos = s_lyingCorpseTile->m_position;
		if(m_position.z == corpsePos.z && m_position.y + 1 == corpsePos.y && m_position.x + 1 >= corpsePos.x && m_position.x <= corpsePos.x + 1)
			items = false;
	}

	if(m_ground)
	{
		if(items && m_ground->isBiggerThanTile())
		{
			m_ground->render(posX, posY, true);
			drawn = true;
		}
		if(m_ground->hasElevation())
			elevation = UTIL_min<Sint32>(ITEM_MAX_ELEVATION, m_ground->getElevation());
	}

	for(std::vector<Item*>::iterator it = m_topItems.begin(), end = m_topItems.end(); it != end; ++it)
	{
		Item* item = (*it);
		if(item->getTopOrder() == 3)
			continue;

		if(items && (item->getTopOrder() != 1 || item->isBiggerThanTile()))
		{
			item->render(posX - elevation, posY - elevation, true);
			drawn = true;
		}
		if(item->hasElevation())
			elevation = UTIL_min<Sint32>(ITEM_MAX_ELEVATION, elevation + item->getElevation());
	}

	for(std::vector<Item*>::reverse_iterator it = m_downItems.rbegin(), end = m_downItems.rend(); it != end; ++it)
	{
		Item* item = (*it);
		if(items)
		{
			item->render(posX - elevation, posY - elevation, true);
			drawn = true;
		}
		if(item->hasElevation())
			elevation = UTIL_min<Sint32>(ITEM_MAX_ELEVATION, elevation + item->getElevation());
	}

	// This tile's lying corpse was just drawn again, over the creatures north and west of it: put
	// them back on top, as render() does. Without their step covers, which could lead back here.
	if(items && m_lyingCorpses)
		reRenderLyingCorpseNeighbours(posX, posY, false);

	for(std::vector<Item*>::iterator it = m_topItems.begin(), end = m_topItems.end(); it != end; ++it)
	{
		Item* item = (*it);
		if(item->getTopOrder() == 3)
			item->renderOnTop(posX, posY, false);
	}

	posX -= elevation;
	posY -= elevation;
	for(std::vector<Creature*>::reverse_iterator it = m_creatures.rbegin(), end = m_creatures.rend(); it != end; ++it)
	{
		Creature* creature = (*it);
		if(!creature->isWalkingCheck())
		{
			creature->render(posX, posY);
			drawn = true;
		}
	}

	for(std::vector<Creature*>::iterator it = m_walkCreatures.begin(), end = m_walkCreatures.end(); it != end; ++it)
	{
		Creature* creature = (*it);
		if(creature->isWalkingCheck())
		{
			creature->render(posX - creature->getWalkOffsetX(), posY - creature->getWalkOffsetY());
			drawn = true;
		}
	}

	for(std::vector<Effect*>::iterator it = m_effects.begin(), end = m_effects.end(); it != end; ++it)
	{
		Effect* effect = (*it);
		if(!effect->isDelayed() && !effect->canBeDeleted())
		{
			effect->render(posX, posY);
			drawn = true;
		}
	}

	for(std::vector<Item*>::iterator it = m_topItems.begin(), end = m_topItems.end(); it != end; ++it)
	{
		Item* item = (*it);
		if(item->getTopOrder() == 3)
		{
			item->renderOnTop(posX + elevation, posY + elevation, true);
			drawn = true;
		}
	}
	return drawn;
}

void Tile::renderStepCover(Creature* creature, Sint32 posX, Sint32 posY)
{
	// A walking creature is drawn with whichever tile of its step is drawn last (the south or east
	// one), so the ground there can't paint over its feet. While it is nearer the step's other tile
	// (the first half of the step for the tile it leaves, the second half for the one it enters) it
	// belongs in the draw order with that tile, as when it stands there: under the front part of the
	// tile's always-on-top items (an open door's frame, an archway; renderTopItems), and under what
	// the tiles after it in its row draw, such as the wall east of a doorway, whose left end overlaps
	// the doorway. Draw those again over the creature. So walking out of a doorway southward keeps
	// it behind the frame and the wall until halfway, and walking in from the south puts it behind
	// them from halfway. The ground and its borders are not drawn again: the creature stands on
	// them. posX/posY is this tile's screen position without elevation.
	const Position& stepPos = (creature->getWalkedPixels() < 16 ? creature->getStepFromPosition() : creature->getStepToPosition());
	if(stepPos.z != m_position.z)
		return;

	// Only a tile drawn before this one: a row above, or this row further west
	if(stepPos.y > m_position.y || (stepPos.y == m_position.y && stepPos.x >= m_position.x))
		return;

	Sint32 stepX = posX + (SDL_static_cast(Sint32, stepPos.x) - SDL_static_cast(Sint32, m_position.x)) * 32;
	Sint32 stepY = posY + (SDL_static_cast(Sint32, stepPos.y) - SDL_static_cast(Sint32, m_position.y)) * 32;
	Tile* stepTile = g_map.getTile(stepPos);
	if(stepTile)
		stepTile->renderTopItems(stepX, stepY);

	// In this row the step tile is the one just west of this tile, so nothing is drawn in between
	if(stepPos.y == m_position.y)
		return;

	// The rest of its row was drawn after it. A sprite reaches at most one tile west of its own, so
	// drawing a tile again can cover the left end of the next tile's sprites: carry on east while a
	// tile draws anything. Always try the first two, since a diagonal step reaches a column east.
	Position eastPos = stepPos;
	for(Sint32 i = 1; i < GAME_MAP_WIDTH; ++i)
	{
		++eastPos.x;
		Tile* eastTile = g_map.getTile(eastPos);
		bool drawn = (eastTile && eastTile->renderAboveGround(stepX + i * 32, stepY, i == 1));
		if(!drawn && i >= 2)
			break;
	}
}

void Tile::reRenderTile(Sint32 posX, Sint32 posY, bool stepCover)
{
	// Draws this tile's creatures, effects and always-on-top items again (over a lying corpse on a
	// tile south or east of it, see reRenderLyingCorpseNeighbours). posX/posY is this tile's screen
	// position without elevation.
	for(std::vector<Item*>::iterator it = m_topItems.begin(), end = m_topItems.end(); it != end; ++it)
	{
		Item* item = (*it);
		if(item->getTopOrder() == 3)
			item->renderOnTop(posX, posY, false);
	}

	posX -= m_tileElevation;
	posY -= m_tileElevation;
	for(std::vector<Creature*>::reverse_iterator it = m_creatures.rbegin(), end = m_creatures.rend(); it != end; ++it)
	{
		Creature* creature = (*it);
		if(!creature->isWalkingCheck())
			creature->render(posX, posY);
	}

	for(std::vector<Creature*>::iterator it = m_walkCreatures.begin(), end = m_walkCreatures.end(); it != end; ++it)
	{
		Creature* creature = (*it);
		if(creature->isWalkingCheck())
		{
			creature->render(posX - creature->getWalkOffsetX(), posY - creature->getWalkOffsetY());
			if(stepCover)
				renderStepCover(creature, posX + m_tileElevation, posY + m_tileElevation);
		}
	}

	// The creatures drawn again above would cover this tile's effects, which go over them
	for(std::vector<Effect*>::iterator it = m_effects.begin(), end = m_effects.end(); it != end; ++it)
	{
		Effect* effect = (*it);
		if(!effect->isDelayed() && !effect->canBeDeleted())
			effect->render(posX, posY);
	}

	for(std::vector<Item*>::iterator it = m_topItems.begin(), end = m_topItems.end(); it != end; ++it)
	{
		Item* item = (*it);
		if(item->getTopOrder() == 3)
			item->renderOnTop(posX + m_tileElevation, posY + m_tileElevation, true);
	}
}

void Tile::renderInformations(Sint32 posX, Sint32 posY, Sint32 drawX, Sint32 drawY, float scale, bool visible)
{
	drawX -= m_tileElevation;
	drawY -= m_tileElevation;
	for(std::vector<Creature*>::reverse_iterator it = m_creatures.rbegin(), end = m_creatures.rend(); it != end; ++it)
	{
		Creature* creature = (*it);
		if(!creature->isWalkingCheck())
			creature->renderInformations(posX, posY, drawX, drawY, scale, visible);
	}

	for(std::vector<Creature*>::iterator it = m_walkCreatures.begin(), end = m_walkCreatures.end(); it != end; ++it)
	{
		Creature* creature = (*it);
		if(creature->isWalkingCheck())
			creature->renderInformations(posX, posY, drawX - creature->getWalkOffsetX(), drawY - creature->getWalkOffsetY(), scale, visible);
	}
}

Uint32 Tile::getThingStackPos(Thing* thing)
{
	Uint32 index = 0;
	if(m_ground)
	{
		if(m_ground == thing)
			return index;

		++index;
	}

	for(std::vector<Item*>::iterator it = m_topItems.begin(), end = m_topItems.end(); it != end; ++it)
	{
		if((*it) == thing)
			return index;

		++index;
	}

	for(std::vector<Creature*>::iterator it = m_creatures.begin(), end = m_creatures.end(); it != end; ++it)
	{
		if((*it) == thing)
			return index;

		++index;
	}

	for(std::vector<Item*>::iterator it = m_downItems.begin(), end = m_downItems.end(); it != end; ++it)
	{
		if((*it) == thing)
			return index;

		++index;
	}
	return index;
}

Uint32 Tile::getUseStackPos(Thing* thing)
{
	if(g_clientVersion < 1230)
		return getThingStackPos(thing);

	Uint32 index = 0;
	if(m_ground)
	{
		if(m_ground == thing)
			return index;

		++index;
	}

	for(std::vector<Item*>::iterator it = m_topItems.begin(), end = m_topItems.end(); it != end; ++it)
	{
		if((*it) == thing)
			return index;

		++index;
	}

	for(std::vector<Item*>::iterator it = m_downItems.begin(), end = m_downItems.end(); it != end; ++it)
	{
		if((*it) == thing)
			return index;

		++index;
	}
	return index;
}

Thing* Tile::getThingByStackPos(Uint32 index)
{
	if(m_ground)
	{
		if(index == 0)
			return m_ground;

		--index;
	}

	Uint32 topItemSize = SDL_static_cast(Uint32, m_topItems.size());
	if(index < topItemSize)
		return m_topItems[index];

	index -= topItemSize;

	Uint32 creatureSize = SDL_static_cast(Uint32, m_creatures.size());
	if(index < creatureSize)
		return m_creatures[index];

	index -= creatureSize;

	Uint32 downItemSize = SDL_static_cast(Uint32, m_downItems.size());
	if(index < downItemSize)
		return m_downItems[index];

	//index -= downItemSize;
	return NULL;
}

Creature* Tile::getTopCreature(Sint32 x, Sint32 y, iRect& rect, float scale)
{
	for(std::vector<Creature*>::reverse_iterator it = m_walkCreatures.rbegin(), end = m_walkCreatures.rend(); it != end; ++it)
	{
		Creature* creature = (*it);
		if(creature->isWalkingCheck())
		{
			std::pair<Sint32, Sint32> displacement = creature->getDisplacement();
			Sint32 xOffset = SDL_static_cast(Sint32, scale * (creature->getOffsetX() - creature->getWalkOffsetX() - displacement.first));
			Sint32 yOffset = SDL_static_cast(Sint32, scale * (creature->getOffsetY() - creature->getWalkOffsetY() - displacement.second));
			iRect irect = iRect(rect.x1 + xOffset, rect.y1 + yOffset, rect.x2, rect.y2);
			if(irect.isPointInside(x, y))
				return creature;
		}
	}

	for(std::vector<Creature*>::iterator it = m_creatures.begin(), end = m_creatures.end(); it != end; ++it)
	{
		Creature* creature = (*it);
		if(!creature->isWalkingCheck())
		{
			std::pair<Sint32, Sint32> displacement = creature->getDisplacement();
			Sint32 xOffset = SDL_static_cast(Sint32, scale * displacement.first);
			Sint32 yOffset = SDL_static_cast(Sint32, scale * displacement.second);
			iRect irect = iRect(rect.x1 - xOffset, rect.y1 - yOffset, rect.x2, rect.y2);
			if(irect.isPointInside(x, y))
				return creature;
		}
	}
	return NULL;
}

Creature* Tile::getTopCreature()
{
	if(!m_creatures.empty())
		return (*m_creatures.begin());

	return NULL;
}

Thing* Tile::getTopLookThing()
{
	for(std::vector<Item*>::iterator it = m_downItems.begin(), end = m_downItems.end(); it != end; ++it)
	{
		Item* item = (*it);
		if(!item->getThingType() || !item->getThingType()->hasFlag(ThingAttribute_LookThrough))
			return item;
	}

	for(std::vector<Item*>::reverse_iterator it = m_topItems.rbegin(), end = m_topItems.rend(); it != end; ++it)
	{
		Item* item = (*it);
		if(!item->getThingType() || !item->getThingType()->hasFlag(ThingAttribute_LookThrough))
			return item;
	}
	return m_ground;
}

Thing* Tile::getTopUseThing()
{
	if(m_ground && m_ground->getThingType() && m_ground->getThingType()->hasFlag(ThingAttribute_ForceUse))
		return m_ground;

	for(std::vector<Item*>::reverse_iterator it = m_topItems.rbegin(), end = m_topItems.rend(); it != end; ++it)
	{
		Item* item = (*it);
		if(item->getThingType() && item->getThingType()->hasFlag(ThingAttribute_ForceUse))
			return item;
	}

	if(!m_downItems.empty())
		return *(m_downItems.begin());

	if(!m_topItems.empty())
		return *(m_topItems.rbegin());

	return m_ground;
}

Thing* Tile::getTopMoveThing()
{
	for(std::vector<Item*>::iterator it = m_downItems.begin(), end = m_downItems.end(); it != end; ++it)
	{
		Item* item = (*it);
		if(item->getThingType() && !item->getThingType()->hasFlag(ThingAttribute_NotMoveable))
			return item;
	}

	Creature* topCreature = getTopCreature();
	if(topCreature)
		return topCreature;

	for(std::vector<Item*>::reverse_iterator it = m_topItems.rbegin(), end = m_topItems.rend(); it != end; ++it)
	{
		Item* item = (*it);
		if(item->getThingType() && !item->getThingType()->hasFlag(ThingAttribute_NotMoveable))
			return item;
	}
	return m_ground;
}

bool Tile::addThing(Thing* thing, bool insertThing, bool moveCreature)
{
	if(!thing)
		return false;

	if(thing->isCreature())
	{
		Creature* creature = thing->getCreature();
		if(insertThing)
			m_creatures.insert(m_creatures.begin(), creature);
		else
			m_creatures.push_back(creature);

		// Set the position first: for the local player stopMove() runs checkLocalCreatureMovement(),
		// which predicts the next step from getCurrentPosition(). A floor change re-adds the player
		// here (not as a move), so the old order predicted the step from the floor just left.
		creature->setCurrentPosition(m_position);
		if(!moveCreature)
			creature->stopMove();
	}
	else if(thing->isItem())
	{
		Item* item = thing->getItem();
		if(!item->getThingType())
		{
			if(insertThing)
				m_downItems.insert(m_downItems.begin(), item);
			else
				m_downItems.push_back(item);

			if(getThingCount() > 10)
			{
				Thing* excessThing = getThingByStackPos(10);
				if(!removeThing(excessThing))
					return false;
			}
			return true;
		}

		if(item->getThingType()->hasFlag(ThingAttribute_Ground))
			m_ground = item;
		else
		{
			Sint32 order = item->getTopOrder();
			if(order == 0)
			{
				if(insertThing)
					m_downItems.insert(m_downItems.begin(), item);
				else
					m_downItems.push_back(item);
			}
			else
			{
				std::vector<Item*>::iterator it = m_topItems.begin(), end = m_topItems.end();
				for(; it != end; ++it)
				{
					Sint32 itOrder = (*it)->getTopOrder();
					if(insertThing)
					{
						if(itOrder >= order)
							break;
					}
					else
					{
						if(itOrder > order)
							break;
					}
				}
				m_topItems.insert(it, item);
			}
		}

		ThingType* tType = item->getThingType();
		if(tType)
		{
			if(tType->hasFlag(ThingAttribute_LyingCorpse))
				m_lyingCorpses = true;

			if(tType->hasFlag(ThingAttribute_Translucent))
				m_hasTranslucentLight = true;
		}
	}
	if(getThingCount() > 10)
	{
		Thing* excessThing = getThingByStackPos(10);
		if(!removeThing(excessThing))
			return false;
	}
	return true;
}

bool Tile::insertThing(Thing* thing, Uint32 stackpos)
{
	if(!thing)
		return false;

	if(thing->isCreature())
	{
		Creature* creature = thing->getCreature();
		stackpos -= SDL_static_cast(Uint32, m_topItems.size()) + (m_ground ? 1 : 0);
		if(stackpos >= SDL_static_cast(Uint32, m_creatures.size()))
			m_creatures.push_back(creature);
		else
			m_creatures.insert(m_creatures.begin() + stackpos, creature);

		// Position before stopMove(), see addThing()
		creature->setCurrentPosition(m_position);
		creature->stopMove();
	}
	else if(thing->isItem())
	{
		Item* item = thing->getItem();
		if(!item->getThingType())
		{
			stackpos -= SDL_static_cast(Uint32, m_topItems.size()) + SDL_static_cast(Uint32, m_creatures.size()) + (m_ground ? 1 : 0);
			if(stackpos >= SDL_static_cast(Uint32, m_downItems.size()))
				m_downItems.push_back(item);
			else
				m_downItems.insert(m_downItems.begin() + stackpos, item);

			if(getThingCount() > 10)
			{
				Thing* excessThing = getThingByStackPos(10);
				if(!removeThing(excessThing))
					return false;
			}
			return true;
		}

		if(item->getThingType()->hasFlag(ThingAttribute_Ground))
		{
			if(stackpos != 0)
				return false;
			else
				m_ground = item;
		}
		else
		{
			Sint32 order = item->getTopOrder();
			if(order == 0)
			{
				stackpos -= SDL_static_cast(Uint32, m_topItems.size()) + SDL_static_cast(Uint32, m_creatures.size()) + (m_ground ? 1 : 0);
				if(stackpos >= SDL_static_cast(Uint32, m_downItems.size()))
					m_downItems.push_back(item);
				else
					m_downItems.insert(m_downItems.begin() + stackpos, item);
			}
			else
			{
				stackpos -= (m_ground ? 1 : 0);
				if(stackpos >= SDL_static_cast(Uint32, m_topItems.size()))
					m_topItems.push_back(item);
				else
					m_topItems.insert(m_topItems.begin() + stackpos, item);
			}
		}

		ThingType* tType = item->getThingType();
		if(tType)
		{
			if(tType->hasFlag(ThingAttribute_LyingCorpse))
				m_lyingCorpses = true;

			if(tType->hasFlag(ThingAttribute_Translucent))
				m_hasTranslucentLight = true;
		}
	}
	if(getThingCount() > 10)
	{
		Thing* excessThing = getThingByStackPos(10);
		if(!removeThing(excessThing))
			return false;
	}
	return true;
}

bool Tile::removeThing(Thing* thing, bool moveCreature)
{
	if(!thing)
		return false;

	if(thing->isCreature())
	{
		Creature* creature = thing->getCreature();
		std::vector<Creature*>::iterator it = std::find(m_creatures.begin(), m_creatures.end(), creature);
		if(it != m_creatures.end())
		{
			if(!moveCreature)
			{
				creature->removeFromDrawnTile();
				creature->stopMove();
			}

			m_creatures.erase(it);
			return true;
		}
	}
	else if(thing->isItem())
	{
		bool removed = false;
		Item* item = thing->getItem();
		if(item == m_ground)
		{
			m_ground = NULL;
			removed = true;
		}

		if(!removed)
		{
			std::vector<Item*>::iterator it = std::find(m_topItems.begin(), m_topItems.end(), item);
			if(it != m_topItems.end())
			{
				m_topItems.erase(it);
				removed = true;
			}
		}

		if(!removed)
		{
			std::vector<Item*>::iterator it = std::find(m_downItems.begin(), m_downItems.end(), item);
			if(it != m_downItems.end())
			{
				m_downItems.erase(it);
				removed = true;
			}
		}

		ThingType* tType = item->getThingType();
		if(tType)
		{
			if(tType->hasFlag(ThingAttribute_LyingCorpse))
				recacheLyingCorpses();

			if(tType->hasFlag(ThingAttribute_Translucent))
				recacheTranslucentLight();
		}

		if(removed)
			delete thing;

		return removed;
	}
	return false;
}

void Tile::addWalkCreature(Creature* creature)
{
	m_walkCreatures.push_back(creature);
}

void Tile::removeWalkCreature(Creature* creature)
{
	std::vector<Creature*>::iterator it = std::find(m_walkCreatures.begin(), m_walkCreatures.end(), creature);
	if(it != m_walkCreatures.end())
		m_walkCreatures.erase(it);
}

void Tile::addEffect(Effect* effect)
{
	if(effect->isTopEffect())
	{
		m_effects.insert(m_effects.begin(), effect);
		return;
	}

	// Effect id 1 (CONST_ME_DRAWBLOOD, the blood hit/cross) must always render above any other
	// effect already playing on this tile (e.g. a rune's own impact effect) to match the real
	// client. The server applies damage - which sends the blood effect - before sending a spell's
	// own impact effect (see Combat::doCombat), so without this the blood ends up drawn first and
	// gets covered by the spell effect drawn after it. Keeping it order-independent (checked both
	// ways) means it stays on top no matter which one the server happens to send first.
	if(effect->getID() == 1)
	{
		m_effects.push_back(effect);
		return;
	}

	std::vector<Effect*>::iterator it = std::find_if(m_effects.begin(), m_effects.end(), [](Effect* e) {return e->getID() == 1;});
	if(it != m_effects.end())
		m_effects.insert(it, effect);
	else
		m_effects.push_back(effect);
}

void Tile::removeMagicEffect(Effect* effect)
{
	std::vector<Effect*>::iterator it = std::find(m_effects.begin(), m_effects.end(), effect);
	if(it != m_effects.end())
		m_effects.erase(it);

	delete effect;
}

void Tile::removeMagicEffects(Uint16 effectId)
{
	for(std::vector<Effect*>::iterator it = m_effects.begin(); it != m_effects.end();)
	{
		if((*it)->getID() == effectId)
		{
			delete (*it);
			it = m_effects.erase(it);
		}
		else
			++it;
	}
}

bool Tile::isLookingPossible()
{
	if(m_ground && (!m_ground->getThingType() || !m_ground->getThingType()->hasFlag(ThingAttribute_LookThrough)))
		return true;

	for(std::vector<Item*>::iterator it = m_topItems.begin(), end = m_topItems.end(); it != end; ++it)
	{
		Item* item = (*it);
		if(!item->getThingType() || !item->getThingType()->hasFlag(ThingAttribute_LookThrough))
			return true;
	}

	for(std::vector<Item*>::iterator it = m_downItems.begin(), end = m_downItems.end(); it != end; ++it)
	{
		Item* item = (*it);
		if(!item->getThingType() || !item->getThingType()->hasFlag(ThingAttribute_LookThrough))
			return true;
	}
	return false;
}

bool Tile::isWalkable(bool countCreatures)
{
	if(!m_ground || (m_ground->getThingType() && m_ground->getThingType()->hasFlag(ThingAttribute_NotWalkable)))
		return false;

	for(std::vector<Creature*>::iterator it = countCreatures ? m_creatures.begin() : m_creatures.end(), end = m_creatures.end(); it != end; ++it)
	{
		Creature* creature = (*it);
		if(creature->isUnpassable())
			return false;
	}

	for(std::vector<Item*>::iterator it = m_topItems.begin(), end = m_topItems.end(); it != end; ++it)
	{
		Item* item = (*it);
		if(item->getThingType() && item->getThingType()->hasFlag(ThingAttribute_NotWalkable))
			return false;
	}

	for(std::vector<Item*>::iterator it = m_downItems.begin(), end = m_downItems.end(); it != end; ++it)
	{
		Item* item = (*it);
		if(item->getThingType() && item->getThingType()->hasFlag(ThingAttribute_NotWalkable))
			return false;
	}
	return true;
}

bool Tile::isPathable()
{
	if(m_ground && m_ground->getThingType() && m_ground->getThingType()->hasFlag(ThingAttribute_NotPathable))
		return false;

	for(std::vector<Item*>::iterator it = m_topItems.begin(), end = m_topItems.end(); it != end; ++it)
	{
		Item* item = (*it);
		if(item->getThingType() && item->getThingType()->hasFlag(ThingAttribute_NotPathable))
			return false;
	}

	for(std::vector<Item*>::iterator it = m_downItems.begin(), end = m_downItems.end(); it != end; ++it)
	{
		Item* item = (*it);
		if(item->getThingType() && item->getThingType()->hasFlag(ThingAttribute_NotPathable))
			return false;
	}
	return true;
}

Sint32 Tile::getHeightCount()
{
	Sint32 height = 0;
	if(m_ground && m_ground->getThingType() && m_ground->getThingType()->hasFlag(ThingAttribute_Elevation))
		++height;

	for(std::vector<Item*>::iterator it = m_topItems.begin(), end = m_topItems.end(); it != end; ++it)
	{
		Item* item = (*it);
		if(item->getThingType() && item->getThingType()->hasFlag(ThingAttribute_Elevation))
			++height;
	}

	for(std::vector<Item*>::iterator it = m_downItems.begin(), end = m_downItems.end(); it != end; ++it)
	{
		Item* item = (*it);
		if(item->getThingType() && item->getThingType()->hasFlag(ThingAttribute_Elevation))
			++height;
	}
	return height;
}

bool Tile::mustHookEast()
{
	if(m_ground && m_ground->getThingType() && m_ground->getThingType()->hasFlag(ThingAttribute_HookEast))
		return true;

	for(std::vector<Item*>::iterator it = m_topItems.begin(), end = m_topItems.end(); it != end; ++it)
	{
		Item* item = (*it);
		if(item->getThingType() && item->getThingType()->hasFlag(ThingAttribute_HookEast))
			return true;
	}

	for(std::vector<Item*>::iterator it = m_downItems.begin(), end = m_downItems.end(); it != end; ++it)
	{
		Item* item = (*it);
		if(item->getThingType() && item->getThingType()->hasFlag(ThingAttribute_HookEast))
			return true;
	}
	return false;
}

bool Tile::mustHookSouth()
{
	if(m_ground && m_ground->getThingType() && m_ground->getThingType()->hasFlag(ThingAttribute_HookSouth))
		return true;

	for(std::vector<Item*>::iterator it = m_topItems.begin(), end = m_topItems.end(); it != end; ++it)
	{
		Item* item = (*it);
		if(item->getThingType() && item->getThingType()->hasFlag(ThingAttribute_HookSouth))
			return true;
	}

	for(std::vector<Item*>::iterator it = m_downItems.begin(), end = m_downItems.end(); it != end; ++it)
	{
		Item* item = (*it);
		if(item->getThingType() && item->getThingType()->hasFlag(ThingAttribute_HookSouth))
			return true;
	}
	return false;
}

void Tile::recacheTranslucentLight()
{
	m_hasTranslucentLight = false;
	if(m_position.z != GAME_PLAYER_FLOOR)
		return;

	if(m_ground && m_ground->getThingType() && m_ground->getThingType()->hasFlag(ThingAttribute_Translucent))
	{
		m_hasTranslucentLight = true;
		return;
	}

	for(std::vector<Item*>::iterator it = m_topItems.begin(), end = m_topItems.end(); it != end; ++it)
	{
		Item* item = (*it);
		if(item->getThingType() && item->getThingType()->hasFlag(ThingAttribute_Translucent))
		{
			m_hasTranslucentLight = true;
			return;
		}
	}

	for(std::vector<Item*>::iterator it = m_downItems.begin(), end = m_downItems.end(); it != end; ++it)
	{
		Item* item = (*it);
		if(item->getThingType() && item->getThingType()->hasFlag(ThingAttribute_Translucent))
		{
			m_hasTranslucentLight = true;
			return;
		}
	}
}

void Tile::recacheLyingCorpses()
{
	m_lyingCorpses = false;
	for(std::vector<Item*>::iterator it = m_topItems.begin(), end = m_topItems.end(); it != end; ++it)
	{
		Item* item = (*it);
		if(item->getThingType() && item->getThingType()->hasFlag(ThingAttribute_LyingCorpse))
		{
			m_lyingCorpses = true;
			return;
		}
	}

	for(std::vector<Item*>::iterator it = m_downItems.begin(), end = m_downItems.end(); it != end; ++it)
	{
		Item* item = (*it);
		if(item->getThingType() && item->getThingType()->hasFlag(ThingAttribute_LyingCorpse))
		{
			m_lyingCorpses = true;
			return;
		}
	}
}

size_t Tile::getThingCount()
{
	return (m_ground ? 1 : 0) + m_topItems.size() + m_downItems.size() + m_creatures.size();
}

Uint16 Tile::getGroundSpeed()
{
	// Raw items.otb ground speed, no 0->150 fallback: matches servers whose walk scheduler uses
	// the raw speed (e.g. TVP / The Violet Project, a TFS 1.4-based 7.72 server). Stock TFS 1.x
	// defaults 0->150 server-side, in which case the original fallback here is the correct match.
	return (m_ground && m_ground->getThingType() ? m_ground->getThingType()->m_groundSpeed : 150);
}

Uint16 Tile::getMinimapSpeed()
{
	// Only the ground and the items decide whether the automap keeps a tile walkable. Creatures move
	// on, but the automap only rewrites a tile when its items change or it comes into view again, so
	// counting them saved every tile a monster - or the player, arriving on a floor - stood on as
	// blocked. Minimap clicks that had to path through such a tile out of view then said "There is
	// no way." (or "Sorry, not possible." on it) about places just walked through.
	if(!isWalkable(false))
		return 0;

	return getGroundSpeed();
}

Uint16 Tile::getMinimapColor()
{
	Uint16 color = 0;
	if(m_ground && m_ground->getThingType())
		color = m_ground->getThingType()->m_minimapColor;

	for(std::vector<Item*>::iterator it = m_topItems.begin(), end = m_topItems.end(); it != end; ++it)
	{
		Item* item = (*it);
		if(item->getThingType() && item->getTopOrder() != 3 && item->getThingType()->m_minimapColor)
			color = item->getThingType()->m_minimapColor;
	}

	for(std::vector<Item*>::iterator it = m_downItems.begin(), end = m_downItems.end(); it != end; ++it)
	{
		Item* item = (*it);
		if(item->getThingType() && item->getThingType()->m_minimapColor)
			color = item->getThingType()->m_minimapColor;
	}

	for(std::vector<Item*>::iterator it = m_topItems.begin(), end = m_topItems.end(); it != end; ++it)
	{
		Item* item = (*it);
		if(item->getThingType() && item->getTopOrder() == 3 && item->getThingType()->m_minimapColor)
			color = item->getThingType()->m_minimapColor;
	}
	return color;
}

bool Tile::hasground()
{
	if(m_ground)
		return true;

	return false;
}

// Walls and other "on bottom" items. On upper floors a wall often stands on a tile without ground,
// and it must still be what you look at or click there, not the floor below
bool Tile::hasBottomItem()
{
	for(std::vector<Item*>::iterator it = m_topItems.begin(), end = m_topItems.end(); it != end; ++it)
	{
		ThingType* ttype = (*it)->getThingType();
		if(ttype && ttype->hasFlag(ThingAttribute_OnBottom) && !ttype->hasFlag(ThingAttribute_LookThrough))
			return true;
	}
	return false;
}

bool Tile::isFullground()
{
	if(m_ground && m_ground->getThingType() && m_ground->getThingType()->hasFlag(ThingAttribute_FullGround))
		return true;

	return false;
}

bool Tile::isLookPossible()
{
	if(m_ground && m_ground->getThingType() && m_ground->getThingType()->hasFlag(ThingAttribute_BlockProjectile))
		return false;

	for(std::vector<Item*>::iterator it = m_topItems.begin(), end = m_topItems.end(); it != end; ++it)
	{
		Item* item = (*it);
		if(item->getThingType() && item->getThingType()->hasFlag(ThingAttribute_BlockProjectile))
			return false;
	}

	for(std::vector<Item*>::iterator it = m_downItems.begin(), end = m_downItems.end(); it != end; ++it)
	{
		Item* item = (*it);
		if(item->getThingType() && item->getThingType()->hasFlag(ThingAttribute_BlockProjectile))
			return false;
	}
	return true;
}

bool Tile::limitsFloorsView(bool isFreeView)
{
	//Ground and walls limits the view
	Thing* firstThing = getThingByStackPos(0);
	if(!firstThing)
		return false;

	//Can be creature so check if item
	Item* item = firstThing->getItem();
	if(!item)
		return false;
	
	ThingType* ttype = item->getThingType();
	if(!ttype)
		return false;

	if(isFreeView)
	{
		if(!ttype->hasFlag(ThingAttribute_DontHide) && (ttype->hasFlag(ThingAttribute_Ground) || ttype->hasFlag(ThingAttribute_OnBottom)))
			return true;
	}
	else if(!ttype->hasFlag(ThingAttribute_DontHide) && (ttype->hasFlag(ThingAttribute_Ground) || (ttype->hasFlag(ThingAttribute_OnBottom) && ttype->hasFlag(ThingAttribute_BlockProjectile))))
		return true;

	return false;
}
