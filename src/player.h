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

#ifndef __FILE_PLAYER_h_
#define __FILE_PLAYER_h_

#include "protocolgame.h"

class Player
{
	public:
		bool isPlaying() const {return (m_protocolGame != NULL);}
		bool isPaused() const {return m_paused;}

		bool loadRecording(const std::string& path);
		void startPlayback();
		void stopPlayback();
		void requestStop() {m_stopRequested = true;}
		void update();

		void togglePause() {m_paused = !m_paused;}
		void increaseSpeed();
		void decreaseSpeed();
		float getSpeed() const {return m_speed;}

		Uint32 getElapsedMs() const {return m_virtualElapsedMs;}
		Uint32 getTotalDurationMs() const {return m_totalDurationMs;}
		const std::string& getCharacterName() const {return m_characterName;}
		Uint32 getClientVersion() const {return m_clientVersion;}

	protected:
		struct RecordEntry
		{
			Uint32 deltaTime;
			Uint32 dataOffset;
			Uint16 length;
		};

		struct SnapshotItem
		{
			Uint16 id = 0;
			Uint16 countOrSubtype = 0;
		};

		struct SnapshotCreature
		{
			Uint32 id = 0;
			Uint8 type = 0;
			std::string name;
			Uint8 health = 100;
			Uint8 direction = 0;
			Uint16 lookType = 0;
			Uint16 lookTypeEx = 0;
			Uint8 lookHead = 0;
			Uint8 lookBody = 0;
			Uint8 lookLegs = 0;
			Uint8 lookFeet = 0;
			Uint8 lookAddons = 0;
			Uint16 lookMount = 0;
			Uint16 lightLevel = 0;
			Uint16 lightColor = 0;
			Uint16 speed = 220;
		};

		struct SnapshotThing
		{
			bool isCreature = false;
			SnapshotItem item;
			SnapshotCreature creature;
		};

		struct SnapshotTile
		{
			Uint16 x = 0;
			Uint16 y = 0;
			Uint8 z = 0;
			std::vector<SnapshotThing> things;
		};

		struct SnapshotEquipment
		{
			Uint8 slot = 0;
			Uint16 id = 0;
			Uint16 countOrSubtype = 0;
		};

		struct MapSnapshot
		{
			bool valid = false;
			Uint32 playerId = 0;
			Uint16 centerX = 0;
			Uint16 centerY = 0;
			Uint8 centerZ = 0;
			std::vector<SnapshotTile> tiles;
			std::vector<SnapshotEquipment> equipment;
		};

		bool readRecording(SDL_RWops* fp);
		void bootstrapMapSnapshot();

		MapSnapshot m_mapSnapshot;
		std::vector<RecordEntry> m_records;
		std::vector<Uint8> m_dataBuffer;
		std::unique_ptr<ProtocolGame> m_protocolGame;
		std::string m_characterName;
		std::string m_worldName;
		std::vector<Uint8> m_features;
		size_t m_nextRecordIndex = 0;
		Uint32 m_clientVersion = 0;
		Uint32 m_nextDueTime = 0;
		Uint32 m_virtualElapsedMs = 0;
		Uint32 m_totalDurationMs = 0;
		float m_speed = 1.0f;
		float m_partialMs = 0.0f;//what is left of a millisecond at the slow speeds
		bool m_paused = false;
		bool m_stopRequested = false;
};

#endif /* __FILE_PLAYER_h_ */
