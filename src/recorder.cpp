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

#include "recorder.h"
#include "protocol.h"
#include "game.h"
#include "map.h"
#include "tile.h"
#include "item.h"
#include "creature.h"
#include "thingManager.h"
#include "GUI/itemUI.h"

extern char g_buffer[4096];
extern std::string g_prefPath;
extern Uint32 g_frameTime;
extern Game g_game;
extern Map g_map;

Recorder g_recorder;

#define RECORDING_MAGIC 0x52594352 //'RYCR'
#define RECORDING_FORMAT_VERSION 5 //5: the protocol features in use are saved too

static void writeItemSnapshot(SDL_RWops* fp, Item* item)
{
	SDL_WriteLE16(fp, item->getID());
	Uint8 subtype = item->getItemSubtype();
	Uint16 countOrSubtype = (subtype != 0 ? SDL_static_cast(Uint16, subtype) : item->getItemCount());
	SDL_WriteLE16(fp, countOrSubtype);
}

static void writeCreatureSnapshot(SDL_RWops* fp, Creature* creature)
{
	SDL_WriteLE32(fp, creature->getId());
	SDL_WriteU8(fp, creature->getType());
	SDL_WriteLEString(fp, creature->getName());
	SDL_WriteU8(fp, creature->getHealth());
	SDL_WriteU8(fp, SDL_static_cast(Uint8, creature->getDirection()));
	SDL_WriteLE16(fp, creature->getLookType());
	SDL_WriteLE16(fp, creature->getLookTypeEx());
	SDL_WriteU8(fp, creature->getOutfitHead());
	SDL_WriteU8(fp, creature->getOutfitBody());
	SDL_WriteU8(fp, creature->getOutfitLegs());
	SDL_WriteU8(fp, creature->getOutfitFeet());
	SDL_WriteU8(fp, creature->getLookAddons());
	SDL_WriteLE16(fp, (creature->getMountType() ? creature->getMountType()->m_id : 0));
	SDL_WriteLE16(fp, creature->getLightRadius());
	SDL_WriteLE16(fp, creature->getLightColor());
	SDL_WriteLE16(fp, creature->getSpeed());
}

static std::string sanitizeRecordingFileName(const std::string& characterName)
{
	std::string safeName;
	safeName.reserve(characterName.length());
	for(size_t i = 0, len = characterName.length(); i < len; ++i)
	{
		char c = characterName[i];
		if((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == ' ' || c == '-' || c == '_')
			safeName.append(1, c);
		else
			safeName.append(1, '_');
	}
	return safeName;
}

bool Recorder::startRecording(const std::string& characterName, const std::string& worldName)
{
	if(m_fileHandle)
		return false;

	time_t startTime = time(NULL);
	SDL_snprintf(g_buffer, sizeof(g_buffer), "%srecording_%s_%" SDL_PRIu64 ".rec", g_prefPath.c_str(), sanitizeRecordingFileName(characterName).c_str(), SDL_static_cast(Uint64, startTime));
	m_fileHandle = SDL_RWFromFile(g_buffer, "wb");
	if(!m_fileHandle)
		return false;

	SDL_WriteLE32(m_fileHandle, RECORDING_MAGIC);
	SDL_WriteLE16(m_fileHandle, RECORDING_FORMAT_VERSION);
	SDL_WriteLE32(m_fileHandle, Protocol::getClientVersion());
	SDL_WriteLE16(m_fileHandle, Protocol::getProtocolVersion());
	SDL_WriteLEString(m_fileHandle, characterName);
	SDL_WriteLEString(m_fileHandle, worldName);
	SDL_WriteLE32(m_fileHandle, SDL_static_cast(Uint32, startTime));

	//The server can switch features on at login, before the recording: the messages can only be read
	//again with the same ones
	SDL_WriteLE16(m_fileHandle, SDL_static_cast(Uint16, GAME_FEATURE_LAST));
	for(Uint32 i = 0; i < GAME_FEATURE_LAST; ++i)
		SDL_WriteU8(m_fileHandle, (g_game.hasGameFeature(SDL_static_cast(GameFeatures, i)) ? 1 : 0));

	//Full snapshot of the current floor (tiles + their ground/items/creatures) as it exists
	//at the moment recording starts. Necessary because none of the opcodes that normally
	//establish this (sent once at login, or whenever the server does a full resend) will ever
	//appear in a mid-session recording - without this, the local player has no outfit, and
	//every creature-move/tile opcode that references an existing tile's stack position silently
	//fails since that tile was never populated to begin with.
	Position center = g_map.getCentralPosition();
	SDL_WriteLE32(m_fileHandle, g_game.getPlayerID());
	SDL_WriteLE16(m_fileHandle, center.x);
	SDL_WriteLE16(m_fileHandle, center.y);
	SDL_WriteU8(m_fileHandle, center.z);

	// Capture ALL floors in awareness range, not just the player's own floor. This mirrors the
	// floor span a real full-map description (ProtocolGame::setMapDescription) populates at login:
	// underground (z > GAME_PLAYER_FLOOR) that's z-2 .. z+2 clamped to GAME_MAP_FLOORS; above
	// ground it's floors 7 .. 0. Capturing only center.z (the previous behaviour) meant every
	// floor above the player when underground was never given its ground/tile structure on
	// playback, so creatures placed there (e.g. monsters one floor up) landed on unbuilt floors
	// and never rendered -- only the player's own floor showed.
	Sint32 startz, endz, zstep;
	if(center.z > GAME_PLAYER_FLOOR)
	{
		startz = SDL_static_cast(Sint32, center.z) - GAME_MAP_AWARERANGE;
		endz = SDL_static_cast(Sint32, center.z) + GAME_MAP_AWARERANGE;
		if(endz > GAME_MAP_FLOORS)
			endz = GAME_MAP_FLOORS;
		zstep = 1;
	}
	else
	{
		startz = GAME_PLAYER_FLOOR;
		endz = 0;
		zstep = -1;
	}

	std::vector<Tile*> tilesToWrite;
	tilesToWrite.reserve(GAME_MAP_WIDTH * GAME_MAP_HEIGHT);
	for(Sint32 nz = startz; nz != endz + zstep; nz += zstep)
	{
		if(nz < 0 || nz > GAME_MAP_FLOORS)
			continue;

		for(Sint32 gy = 0; gy < GAME_MAP_HEIGHT; ++gy)
		{
			for(Sint32 gx = 0; gx < GAME_MAP_WIDTH; ++gx)
			{
				Position pos(SDL_static_cast(Uint16, center.x + gx - (MAP_WIDTH_OFFSET - 1)), SDL_static_cast(Uint16, center.y + gy - (MAP_HEIGHT_OFFSET - 1)), SDL_static_cast(Uint8, nz));
				Tile* tile = g_map.getTile(pos);
				if(tile && tile->getThingCount() > 0)
					tilesToWrite.push_back(tile);
			}
		}
	}

	SDL_WriteLE32(m_fileHandle, SDL_static_cast(Uint32, tilesToWrite.size()));
	for(std::vector<Tile*>::iterator it = tilesToWrite.begin(), end = tilesToWrite.end(); it != end; ++it)
	{
		Tile* tile = (*it);
		Position& pos = tile->getPosition();
		SDL_WriteLE16(m_fileHandle, pos.x);
		SDL_WriteLE16(m_fileHandle, pos.y);
		SDL_WriteU8(m_fileHandle, pos.z);

		size_t thingCount = tile->getThingCount();
		SDL_WriteU8(m_fileHandle, SDL_static_cast(Uint8, thingCount));
		for(size_t stackPos = 0; stackPos < thingCount; ++stackPos)
		{
			Thing* thing = tile->getThingByStackPos(SDL_static_cast(Uint32, stackPos));
			if(thing && thing->isCreature())
			{
				SDL_WriteU8(m_fileHandle, 1);
				writeCreatureSnapshot(m_fileHandle, thing->getCreature());
			}
			else if(thing && thing->isItem())
			{
				SDL_WriteU8(m_fileHandle, 0);
				writeItemSnapshot(m_fileHandle, thing->getItem());
			}
			else
				SDL_WriteU8(m_fileHandle, 0xFF); //placeholder, keeps stack positions aligned on decode
		}
	}

	//Snapshot of the local player's 10 equipment slots (helmet, armor, weapon, shield, etc.).
	//The opcode that would normally dump the full inventory at login (0xF5) isn't implemented by
	//this client at all - equipment is only ever built up via incremental transform/remove deltas,
	//which have nothing to apply to in a mid-session recording without this baseline.
	std::vector<Uint8> equippedSlots;
	for(Uint8 slot = 0; slot < SLOT_LAST; ++slot)
	{
		if(g_game.getInventoryItem(slot))
			equippedSlots.push_back(slot);
	}

	SDL_WriteU8(m_fileHandle, SDL_static_cast(Uint8, equippedSlots.size()));
	for(std::vector<Uint8>::iterator it = equippedSlots.begin(), end = equippedSlots.end(); it != end; ++it)
	{
		Uint8 slot = (*it);
		ItemUI* item = g_game.getInventoryItem(slot);
		SDL_WriteU8(m_fileHandle, slot);
		SDL_WriteLE16(m_fileHandle, item->getID());
		Uint8 subtype = item->getItemSubtype();
		Uint16 countOrSubtype = (subtype != 0 ? SDL_static_cast(Uint16, subtype) : item->getItemCount());
		SDL_WriteLE16(m_fileHandle, countOrSubtype);
	}

	m_lastRecordTime = g_frameTime;
	return true;
}

void Recorder::stopRecording()
{
	if(!m_fileHandle)
		return;

	SDL_RWclose(m_fileHandle);
	m_fileHandle = NULL;
}

void Recorder::recordMessage(const Uint8* data, Uint16 length)
{
	if(!m_fileHandle || length == 0)
		return;

	Uint32 deltaTime = g_frameTime - m_lastRecordTime;
	m_lastRecordTime = g_frameTime;

	SDL_WriteLE32(m_fileHandle, deltaTime);
	SDL_WriteLE16(m_fileHandle, length);
	SDL_RWwrite(m_fileHandle, data, 1, length);
}
