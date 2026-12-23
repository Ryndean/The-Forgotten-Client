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

#include "player.h"
#include "engine.h"
#include "game.h"
#include "map.h"
#include "tile.h"
#include "item.h"
#include "creature.h"
#include "light.h"
#include "GUI/itemUI.h"

extern Engine g_engine;
extern Uint32 g_frameDiff;
extern Game g_game;
extern Map g_map;
extern LightSystem g_light;

Player g_player;

#define RECORDING_MAGIC 0x52594352 //'RYCR'
#define RECORDING_FORMAT_VERSION 5
#define RECORDING_FORMAT_VERSION_NOFEATURES 4 //the same without the list of protocol features

static const float SpeedSteps[] = {0.25f, 0.5f, 1.0f, 2.0f, 4.0f, 8.0f, 16.0f, 32.0f, 64.0f, 128.0f, 256.0f};
#define SPEED_STEPS_COUNT (SDL_arraysize(SpeedSteps))

bool Player::loadRecording(const std::string& path)
{
	SDL_RWops* fp = SDL_RWFromFile(path.c_str(), "rb");
	if(!fp)
		return false;

	bool result = readRecording(fp);
	SDL_RWclose(fp);
	return result;
}

bool Player::readRecording(SDL_RWops* fp)
{
	//Recordings are shared between players, so nothing in the file is trusted: it may be cut off, damaged
	//or made up. The counts are only believed as far as there is file left to read.
	Sint64 fileSize = SDL_RWsize(fp);
	if(fileSize <= 0)
		return false;

	if(SDL_ReadLE32(fp) != RECORDING_MAGIC)
		return false;

	Uint16 formatVersion = SDL_ReadLE16(fp);
	if(formatVersion != RECORDING_FORMAT_VERSION && formatVersion != RECORDING_FORMAT_VERSION_NOFEATURES)
		return false;

	m_clientVersion = SDL_ReadLE32(fp);
	SDL_ReadLE16(fp); //protocol version, informational only
	m_characterName = SDL_ReadLEString(fp);
	m_worldName = SDL_ReadLEString(fp);
	SDL_ReadLE32(fp); //start timestamp, informational only

	m_features.clear();
	if(formatVersion >= RECORDING_FORMAT_VERSION)
	{
		Uint16 featureCount = SDL_ReadLE16(fp);
		if(SDL_RWtell(fp) + SDL_static_cast(Sint64, featureCount) > fileSize)
			return false;

		m_features.resize(featureCount, 0);
		for(Uint16 i = 0; i < featureCount; ++i)
			m_features[i] = SDL_ReadU8(fp);
	}

	m_mapSnapshot = MapSnapshot();
	m_mapSnapshot.valid = true;
	m_mapSnapshot.playerId = SDL_ReadLE32(fp);
	m_mapSnapshot.centerX = SDL_ReadLE16(fp);
	m_mapSnapshot.centerY = SDL_ReadLE16(fp);
	m_mapSnapshot.centerZ = SDL_ReadU8(fp);

	if(m_mapSnapshot.centerZ > GAME_MAP_FLOORS)
		return false;

	Uint32 tileCount = SDL_ReadLE32(fp);
	if(tileCount > (GAME_MAP_FLOORS + 1) * GAME_MAP_HEIGHT * GAME_MAP_WIDTH)
		return false;

	m_mapSnapshot.tiles.reserve(tileCount);
	for(Uint32 i = 0; i < tileCount; ++i)
	{
		if(SDL_RWtell(fp) >= fileSize)
			return false;

		SnapshotTile tile;
		tile.x = SDL_ReadLE16(fp);
		tile.y = SDL_ReadLE16(fp);
		tile.z = SDL_ReadU8(fp);
		if(tile.z > GAME_MAP_FLOORS)
			return false;

		Uint8 thingCount = SDL_ReadU8(fp);
		tile.things.reserve(thingCount);
		for(Uint8 t = 0; t < thingCount; ++t)
		{
			Uint8 tag = SDL_ReadU8(fp);
			SnapshotThing thing;
			if(tag == 1)
			{
				thing.isCreature = true;
				SnapshotCreature& c = thing.creature;
				c.id = SDL_ReadLE32(fp);
				c.type = SDL_ReadU8(fp);
				c.name = SDL_ReadLEString(fp);
				c.health = SDL_ReadU8(fp);
				c.direction = SDL_ReadU8(fp);
				c.lookType = SDL_ReadLE16(fp);
				c.lookTypeEx = SDL_ReadLE16(fp);
				c.lookHead = SDL_ReadU8(fp);
				c.lookBody = SDL_ReadU8(fp);
				c.lookLegs = SDL_ReadU8(fp);
				c.lookFeet = SDL_ReadU8(fp);
				c.lookAddons = SDL_ReadU8(fp);
				c.lookMount = SDL_ReadLE16(fp);
				c.lightLevel = SDL_ReadLE16(fp);
				c.lightColor = SDL_ReadLE16(fp);
				c.speed = SDL_ReadLE16(fp);
			}
			else if(tag == 0)
			{
				thing.isCreature = false;
				thing.item.id = SDL_ReadLE16(fp);
				thing.item.countOrSubtype = SDL_ReadLE16(fp);
			}
			else
				continue; //placeholder entry, nothing further to read

			tile.things.push_back(std::move(thing));
		}
		m_mapSnapshot.tiles.push_back(std::move(tile));
	}

	if(SDL_RWtell(fp) >= fileSize)
		return false;

	Uint8 equipmentCount = SDL_ReadU8(fp);
	m_mapSnapshot.equipment.reserve(equipmentCount);
	for(Uint8 i = 0; i < equipmentCount; ++i)
	{
		SnapshotEquipment eq;
		eq.slot = SDL_ReadU8(fp);
		eq.id = SDL_ReadLE16(fp);
		eq.countOrSubtype = SDL_ReadLE16(fp);
		if(eq.slot < SLOT_LAST)
			m_mapSnapshot.equipment.push_back(eq);
	}

	m_records.clear();
	m_dataBuffer.clear();
	m_totalDurationMs = 0;

	static Uint8 payload[INPUTMESSAGE_SIZE];
	//A recording that ends in the middle of a message (the client was closed hard) plays up to there
	Sint64 position = SDL_RWtell(fp);
	while(position + 6 <= fileSize)
	{
		RecordEntry entry;
		entry.deltaTime = SDL_ReadLE32(fp);
		entry.length = SDL_ReadLE16(fp);
		position += 6 + entry.length;
		if(position > fileSize)
			break;

		if(entry.length > 0)
		{
			if(SDL_RWread(fp, payload, 1, entry.length) != entry.length)
				break;

			entry.dataOffset = SDL_static_cast(Uint32, m_dataBuffer.size());
			m_dataBuffer.insert(m_dataBuffer.end(), payload, payload + entry.length);
		}
		else
			entry.dataOffset = 0;

		m_totalDurationMs += entry.deltaTime;
		m_records.push_back(entry);
	}

	return true;
}

void Player::startPlayback()
{
	for(size_t i = 0; i < m_features.size() && i < GAME_FEATURE_LAST; ++i)
		g_game.forceGameFeature(SDL_static_cast(GameFeatures, i), (m_features[i] != 0));

	m_protocolGame = std::make_unique<ProtocolGame>();
	g_engine.processGameStart();
	m_protocolGame->markGameInitialized();
	bootstrapMapSnapshot();

	m_nextRecordIndex = 0;
	m_virtualElapsedMs = 0;
	m_nextDueTime = (m_records.empty() ? 0 : m_records[0].deltaTime);
	m_paused = false;
	m_speed = 1.0f;
	m_partialMs = 0.0f;
	m_stopRequested = false;
}

void Player::bootstrapMapSnapshot()
{
	//Reconstructs the current floor (tiles, ground/items, and creatures including the local
	//player) from the snapshot captured at record-start, since none of the opcodes that normally
	//establish this (sent once at login, or on a full resend) are ever present in a mid-session
	//recording - without this, tiles are never populated to begin with, so every subsequent
	//creature-move/tile opcode that references an existing tile's stack position silently fails.
	if(!m_mapSnapshot.valid)
		return;

	Position center(m_mapSnapshot.centerX, m_mapSnapshot.centerY, m_mapSnapshot.centerZ);

	g_game.setPlayerID(m_mapSnapshot.playerId);
	g_map.changeMap(DIRECTION_INVALID);
	g_map.setCentralPosition(center);
	g_map.needUpdateCache();
	g_light.changeFloor(center.z);

	for(std::vector<SnapshotTile>::iterator it = m_mapSnapshot.tiles.begin(), end = m_mapSnapshot.tiles.end(); it != end; ++it)
	{
		SnapshotTile& snapTile = (*it);
		Position pos(snapTile.x, snapTile.y, snapTile.z);
		Tile* tile = g_map.getTileOrCreate(pos);
		if(!tile)
			continue;

		for(std::vector<SnapshotThing>::iterator thingIt = snapTile.things.begin(), thingEnd = snapTile.things.end(); thingIt != thingEnd; ++thingIt)
		{
			SnapshotThing& snapThing = (*thingIt);
			if(snapThing.isCreature)
			{
				SnapshotCreature& c = snapThing.creature;
				Creature* creature = new Creature();
				creature->setId(c.id);
				creature->setType(c.type);
				creature->setName(c.name);
				g_map.addCreatureById(c.id, creature);

				creature->setHealth(c.health);
				creature->turnDirection(SDL_static_cast(Direction, c.direction));
				creature->setOutfit(c.lookType, c.lookTypeEx, c.lookHead, c.lookBody, c.lookLegs, c.lookFeet, c.lookAddons, c.lookMount);
				creature->setSpeed(c.speed);
				Uint16 light[2] = {c.lightLevel, c.lightColor};
				creature->setLight(light);

				tile->addThing(creature);
				if(c.id == m_mapSnapshot.playerId)
				{
					g_map.setLocalCreature(creature);
					creature->setLocalCreature(true);
				}
			}
			else
				tile->addThing(Item::createItem(pos, snapThing.item.id, snapThing.item.countOrSubtype));
		}
	}

	for(std::vector<SnapshotEquipment>::iterator it = m_mapSnapshot.equipment.begin(), end = m_mapSnapshot.equipment.end(); it != end; ++it)
	{
		SnapshotEquipment& eq = (*it);
		g_game.processTransformInventoryItem(eq.slot, ItemUI::createItemUI(eq.id, eq.countOrSubtype));
	}
}

void Player::stopPlayback()
{
	if(!m_protocolGame)
		return;

	g_engine.processGameEnd();
	m_protocolGame.reset();
	m_records.clear();
	m_dataBuffer.clear();
	m_characterName.clear();
	m_worldName.clear();
}

void Player::update()
{
	if(!isPlaying())
		return;

	if(m_stopRequested)
	{
		m_stopRequested = false;
		stopPlayback();
		return;
	}

	if(m_paused)
		return;

	//At a high frame rate a slow speed is less than a millisecond per frame, so the rest is kept
	m_partialMs += SDL_static_cast(float, g_frameDiff) * m_speed;
	Uint32 passedMs = SDL_static_cast(Uint32, m_partialMs);
	m_partialMs -= SDL_static_cast(float, passedMs);
	m_virtualElapsedMs += passedMs;
	while(m_nextRecordIndex < m_records.size() && m_virtualElapsedMs >= m_nextDueTime)
	{
		RecordEntry& rec = m_records[m_nextRecordIndex];
		if(rec.length > 0)
			m_protocolGame->feedRecordedMessage(&m_dataBuffer[rec.dataOffset], rec.length);

		++m_nextRecordIndex;
		if(m_nextRecordIndex < m_records.size())
			m_nextDueTime += m_records[m_nextRecordIndex].deltaTime;
	}

	if(m_nextRecordIndex >= m_records.size())
		stopPlayback();
}

void Player::increaseSpeed()
{
	for(size_t i = 0; i < SPEED_STEPS_COUNT; ++i)
	{
		if(SpeedSteps[i] > m_speed)
		{
			m_speed = SpeedSteps[i];
			return;
		}
	}
}

void Player::decreaseSpeed()
{
	for(size_t i = SPEED_STEPS_COUNT; i > 0; --i)
	{
		if(SpeedSteps[i - 1] < m_speed)
		{
			m_speed = SpeedSteps[i - 1];
			return;
		}
	}
}
