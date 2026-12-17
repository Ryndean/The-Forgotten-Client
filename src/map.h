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

#ifndef __FILE_MAP_h_
#define __FILE_MAP_h_

#include "position.h"
#include "screenText.h"

#include <queue>

#define MAP_WIDTH_OFFSET (GAME_MAP_WIDTH / 2)
#define MAP_HEIGHT_OFFSET (GAME_MAP_HEIGHT / 2)

class Tile;
class Effect;
class DistanceEffect;
class AnimatedText;
class StaticText;
class Creature;

typedef std::unordered_map<Uint32, Creature*> knownCreatures;

// The route search of the original client (see Map::findPath): a grid of squares around the start,
// searched backwards from the destination
static const Sint32 PATHFIND_MAX_DISTANCE = 110;
static const Sint32 PATHFIND_GRID_RADIUS = PATHFIND_MAX_DISTANCE + 1; // the outermost ring is a wall
static const Sint32 PATHFIND_GRID_SIZE = (PATHFIND_GRID_RADIUS * 2) + 1;

struct PathNode
{
	Sint32 x, y; // offset from the start
	Sint32 cost; // what stepping onto the square costs: its ground speed, at most 250 (255 when blocked)
	Sint32 g; // cost of the cheapest route found from here to the destination
	Sint32 f; // g plus the estimate to the start, the queue's order; unset until first queued
	Sint32 parent; // next square towards the destination, -1 none
	Sint32 queued; // number of its newest entry in the queue, -1 none
	bool blocked;
	bool open;
};

// A square waiting in the search's queue: the lowest estimate goes first, the newest of equal ones
struct PathQueueEntry
{
	Sint32 f;
	Sint32 queued;
	Sint32 index;
	bool operator<(const PathQueueEntry& other) const {return (f != other.f ? f > other.f : queued < other.queued);}
};

class Map
{
	public:
		Map();
		~Map();

		// non-copyable
		Map(const Map&) = delete;
		Map& operator=(const Map&) = delete;

		// non-moveable
		Map(Map&&) = delete;
		Map& operator=(Map&&) = delete;

		Tile* getTile(const Position& position);
		Tile* getTileOrCreate(const Position& position);
		Tile* resetTile(const Position& position, Sint32 offset);
		void cleanTile(const Position& position, Sint32 offset);

		void update();
		void render();
		void renderInformations(Sint32 px, Sint32 py, Sint32 pw, Sint32 ph, float scale, Sint32 scaledSize);

		// timedLength: the length the time on screen goes by, when text has more than the message (a name)
		void addOnscreenText(OnscreenMessages position, MessageMode mode, const std::string& text, size_t timedLength = std::string::npos);
		void addAnimatedText(const Position& position, Uint8 color, const std::string& text);
		void addStaticText(const Position& position, const std::string& name, MessageMode mode, const std::string& text);
		void changeMap(Direction direction);

		void checkMagicEffects();
		void checkDistanceEffects();
		void addDistanceEffect(DistanceEffect* distanceEffect, Uint8 posZ);
		void removeMagicEffects(Uint8 posZ);
		void removeMagicEffects(const Position& position, Uint16 effectId);

		// mustReach = false (a minimap click): a blocked destination is not refused, the route stops on the
		// square beside it and stopsBeside is set
		PathFind findPath(std::vector<Direction>& directions, const Position& startPos, const Position& endPos, bool mustReach = true, bool* stopsBeside = NULL);
		Tile* findTile(Sint32 x, Sint32 y, iRect& gameWindow, Sint32 scaledSize, float scale, Creature*& topCreature, bool multifloor);
		bool findScreenCell(Sint32 x, Sint32 y, iRect& gameWindow, Sint32 scaledSize, float scale, Sint32& cellX, Sint32& cellY);

		Creature* getLocalCreature() {return m_localCreature;}
		void setLocalCreature(Creature* creature) {m_localCreature = creature;}

		void resetCreatures();
		void addCreatureById(Uint32 creatureId, Creature* creature);
		void removeCreatureById(Uint32 creatureId);
		Creature* getCreatureById(Uint32 creatureId);
		knownCreatures& getKnownCreatures() {return m_knownCreatures;}

		void setCentralPosition(Position pos);
		SDL_INLINE Position& getCentralPosition() {return m_centerPosition;}

		SDL_INLINE void needUpdateCache() {m_needUpdateCache = true;}
		void updateCacheMap();

	protected:
		knownCreatures m_knownCreatures;
		std::vector<DistanceEffect*> m_distanceEffects[GAME_MAP_FLOORS + 1];
		std::vector<AnimatedText*> m_animatedTexts;
		std::vector<StaticText*> m_staticTexts;
		Tile* m_tiles[GAME_MAP_FLOORS + 1][GAME_MAP_HEIGHT][GAME_MAP_WIDTH] = {};

		Creature* m_localCreature = NULL;
		Position m_centerPosition;
		ScreenText m_onscreenMessages[ONSCREEN_MESSAGE_LAST] = {ONSCREEN_MESSAGE_BOTTOM, ONSCREEN_MESSAGE_CENTER_LOW, ONSCREEN_MESSAGE_CENTER_HIGH, ONSCREEN_MESSAGE_TOP};
		
		Uint32 m_magicEffectsTime = 0;
		Uint32 m_distanceEffectsTime = 0;

		Sint32 m_cachedFirstVisibleGround[GAME_MAP_HEIGHT][GAME_MAP_WIDTH] = {};
		Sint32 m_cachedFirstFullGrounds[GAME_MAP_HEIGHT][GAME_MAP_WIDTH] = {};
		Sint32 m_cachedLastVisibleFloor = 7;
		Sint32 m_cachedFirstVisibleFloor = 0;

		bool m_needUpdateCache = true;
};

#endif /* __FILE_MAP_h_ */
