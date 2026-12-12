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
	// Draws this tile as the 7.72 client does. Map::render draws the tiles column by column, west
	// to east, each column north to south. Here: the ground and the items, each raised by the
	// elevation of those under it; over a lying corpse, what stands on the tiles north-west, west
	// and north of it again; the creatures this tile's square draws (renderCreatures); the
	// effects; and last the always-on-top items, whole.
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

	// A lying corpse's sprite reaches over the tiles north-west, west and north of this one, which
	// were drawn before it. The 7.72 client then draws those three again, in this order, without
	// their items, so whatever stands there is in front of the corpse. Only what stands in their
	// squares counts: a creature walking away from one of them is covered once it is drawn with
	// the next tile.
	if(m_lyingCorpses)
	{
		Tile* tile = g_map.getTile(Position(SDL_static_cast(Uint16, m_position.x - 1), SDL_static_cast(Uint16, m_position.y - 1), m_position.z));
		if(tile)
			tile->reRenderTile(posX - 32, posY - 32);

		tile = g_map.getTile(Position(SDL_static_cast(Uint16, m_position.x - 1), m_position.y, m_position.z));
		if(tile)
			tile->reRenderTile(posX - 32, posY);

		tile = g_map.getTile(Position(m_position.x, SDL_static_cast(Uint16, m_position.y - 1), m_position.z));
		if(tile)
			tile->reRenderTile(posX, posY - 32);
	}

	renderCreatures(posX - m_tileElevation, posY - m_tileElevation);
	renderEffects(posX - m_tileElevation, posY - m_tileElevation, true);
	renderTopItems(posX, posY, visible_tile);
}

void Tile::reRenderTile(Sint32 posX, Sint32 posY)
{
	// What render() draws above the items, again, at the elevation the items gave this tile (a
	// lying corpse south or east of it calls this, see render). posX/posY is this tile's screen
	// position without elevation.
	renderCreatures(posX - m_tileElevation, posY - m_tileElevation);
	renderEffects(posX - m_tileElevation, posY - m_tileElevation, false);
	renderTopItems(posX, posY, true);
}

void Tile::renderCreatures(Sint32 posX, Sint32 posY)
{
	// The 7.72 client draws a creature with the tile whose square holds the bottom-right corner of
	// its sprite's 32x32 base, after the walk offset and the outfit's displacement. A creature
	// standing still is drawn with its own tile (its sprite sits 8 pixels up and left). One walking
	// is drawn with the tile it leaves until it is 8 pixels into the step and with the tile it
	// enters after that, so what the tiles after the first one draw covers it, and a tall item
	// south of its start covers it only for those first pixels. The tile looks for such creatures
	// on itself and the eight tiles around it, takes at most 10, draws them north to south and
	// then west to east, and draws them all at its own elevation. posX/posY is this tile's screen
	// position with its elevation subtracted.
	struct CellCreature
	{
		Creature* creature;
		Sint32 relX;
		Sint32 relY;
		Sint32 tileX;
		Sint32 tileY;
	};

	CellCreature cell[10];
	Sint32 count = 0;
	for(Sint32 dx = -1; dx <= 1; ++dx)
	{
		for(Sint32 dy = -1; dy <= 1; ++dy)
		{
			Tile* tile = this;
			if(dx != 0 || dy != 0)
				tile = g_map.getTile(Position(SDL_static_cast(Uint16, m_position.x + dx), SDL_static_cast(Uint16, m_position.y + dy), m_position.z));
			if(!tile)
				continue;

			for(size_t i = 0; i < tile->m_creatures.size() && count < 10; ++i)
			{
				Creature* creature = tile->m_creatures[i];
				// An invisible monster isn't drawn at all; an invisible player is drawn as the shimmer
				if(creature->getLookType() == 0 && creature->getLookTypeEx() == 0 && !creature->isPlayer())
					continue;

				creature->update();
				// A walking creature's offset counts from the tile it walks to. That is the tile it
				// is on, except for the local player's own step before the server confirms it.
				const Position& stand = (creature->isWalkingCheck() ? creature->getStepToPosition() : tile->m_position);
				if(stand.z != m_position.z)
					continue;

				std::pair<Sint32, Sint32> displacement = creature->getDisplacement();
				Sint32 tileX = (SDL_static_cast(Sint32, stand.x) - SDL_static_cast(Sint32, m_position.x)) * 32;
				Sint32 tileY = (SDL_static_cast(Sint32, stand.y) - SDL_static_cast(Sint32, m_position.y)) * 32;
				Sint32 relX = tileX - displacement.first + creature->getOffsetX();
				Sint32 relY = tileY - displacement.second + creature->getOffsetY();
				if(relX <= -32 || relX > 0 || relY <= -32 || relY > 0)
					continue;

				cell[count].creature = creature;
				cell[count].relX = relX;
				cell[count].relY = relY;
				cell[count].tileX = tileX;
				cell[count].tileY = tileY;
				++count;
			}
		}
	}

	// The 7.72 client's own sort, which also reverses creatures that share a spot: of several
	// standing on one tile, the first in the stack is drawn last, on top
	for(Sint32 i = 0; i < count - 1; ++i)
	{
		for(Sint32 j = i + 1; j < count; ++j)
		{
			if(cell[j].relY < cell[i].relY || (cell[j].relY == cell[i].relY && cell[j].relX <= cell[i].relX))
				std::swap(cell[i], cell[j]);
		}
	}

	for(Sint32 i = 0; i < count; ++i)
		cell[i].creature->render(posX + cell[i].tileX, posY + cell[i].tileY);
}

void Tile::renderEffects(Sint32 posX, Sint32 posY, bool deleteFinished)
{
	// posX/posY is this tile's screen position with its elevation subtracted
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
			if(deleteFinished)
			{
				delete effect;
				it = m_effects.erase(it);
			}
			else
				++it;
		}
		else
		{
			// Drawn with its own tile, over the creatures it draws, as the 7.72 client does: tiles
			// drawn later (south and east) cover it, e.g. a wall south of the player hides the
			// effect's lower part just as it hides the player's feet
			effect->render(posX, posY);
			++it;
		}
	}
}

void Tile::renderTopItems(Sint32 posX, Sint32 posY, bool visible_tile)
{
	// The always-on-top items (open doors, archways), whole, over everything else this tile draws.
	// posX/posY is this tile's screen position without elevation: they don't rise with it.
	for(std::vector<Item*>::iterator it = m_topItems.begin(), end = m_topItems.end(); it != end; ++it)
	{
		Item* item = (*it);
		if(item->getTopOrder() == 3)
			item->render(posX, posY, visible_tile);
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
	// As in the original client: a square is blocked while anything on it is in the way, a creature
	// too, or an item that keeps routes off it (a field, for example); otherwise it keeps its ground
	// speed, at most 250 (it is stored in a byte; 0 means blocked). The automap rewrites a square on
	// every change to it in view, a creature arriving, leaving, dying or moving included, so a creature
	// only stays on it when it was still there as the square went out of view: a monster last seen in
	// a narrow corridor blocks routes through it until the corridor is seen again. (Creatures used to
	// be counted without those rewrites: our server drops a corpse before it removes the dead monster,
	// so every kill spot was saved as blocked and minimap clicks back through it said "There is no
	// way.")
	if(!isWalkable(false) || !m_creatures.empty() || !isPathable())
		return 0;

	return UTIL_min<Uint16>(250, getGroundSpeed());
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
