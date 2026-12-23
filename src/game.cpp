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

#include "game.h"
#include "engine.h"
#include "player.h"
#include "map.h"
#include "tile.h"
#include "creature.h"
#include "protocolgame.h"
#include "protocolfeatures.h"
#include "connection.h"
#include "automap.h"
#include "container.h"

#include "GUI/itemUI.h"
#include "GUI/Chat.h"

Game g_game;
extern Map g_map;
extern Chat g_chat;
extern Engine g_engine;
extern Automap g_automap;
extern Connection* g_connection;
extern Player g_player;
extern Uint32 g_frameTime;
extern Uint32 g_frameDiff;

Game::Game() : m_autoWalkDestination(0xFFFF, 0xFFFF, 0xFF), m_limitWalkDestination(0xFFFF, 0xFFFF, 0xFF), m_lastCancelWalkPos(0xFFFF, 0xFFFF, 0xFF), m_heightBlockStopPos(0xFFFF, 0xFFFF, 0xFF)
{
	for(Uint8 skill = 0; skill < Skills_LastAdditionalSkill; ++skill)
	{
		m_playerSkillsLevel[skill] = 10;
		m_playerSkillsBaseLevel[skill] = 10;
		m_playerSkillsLevelPercent[skill] = 0;
	}
}

Game::~Game()
{
	reset();
}

void Game::reset()
{
	m_serverUpdate = false;
	m_movementDeferred = false;
	m_startingAutoWalk = false;
	m_autoWalkClicked = false;
	m_stopWalkPending = false;
	m_takeoverWalkStartTime = 0;
	m_actionCancelUntil = 0;
	m_walkRetryAfterAction = false;
	m_actionSentTime = 0;
	m_actionEndsWalk = false;
	m_pendingSays.clear();
	m_lastSayTime = 0;
	m_serverAsked = false;
	m_serverSilent = false;
	m_logoutWaiting = false;
	m_autoWalkDestination = Position(0xFFFF, 0xFFFF, 0xFF);
	m_limitWalkDestination = Position(0xFFFF, 0xFFFF, 0xFF);
	m_lastCancelWalkPos = Position(0xFFFF, 0xFFFF, 0xFF);
	m_cancelWalkCounter = 0;
	m_autoWalkDirections.clear();

	m_playerBaseXpGain = 100;
	m_playerTournamentFactor = 0;
	m_playerVoucherXpGain = 0;
	m_playerGrindingXpGain = 0;
	m_playerStoreXpGain = 0;
	m_playerHuntingXpGain = 100;

	m_playerMovement = DIRECTION_INVALID;
	m_playerCurrentDir = DIRECTION_INVALID;
	m_playerLastDir = DIRECTION_INVALID;
	for(size_t i = SLOT_HEAD; i < SLOT_LAST; ++i)
	{
		if(m_inventoryItem[i])
		{
			delete m_inventoryItem[i];
			m_inventoryItem[i] = NULL;
		}
	}
	for(size_t i = 0; i < GAME_MAX_CONTAINERS; ++i)
	{
		m_containerRefreshPending[i] = false;
		if(m_containers[i])
		{
			delete m_containers[i];
			m_containers[i] = NULL;
		}
	}
}

void Game::clientChangeVersion(Uint32 clientVersion, Uint32 fileVersion)
{
	getProtocolFeatureManager().applyForServer(clientVersion, fileVersion, g_engine.getClientHost(), g_engine.getClientPort());
}

void Game::applyDefaultFeaturesForVersion(Uint32 clientVersion, Uint32 fileVersion)
{
	m_gameFeatures.reset();
	enableGameFeature(GAME_FEATURE_UPDATE_TILE);
	if(clientVersion >= 770)
	{
		enableGameFeature(GAME_FEATURE_XTEA);
		enableGameFeature(GAME_FEATURE_RSA1024);
		enableGameFeature(GAME_FEATURE_MESSAGE_STATEMENT);
		enableGameFeature(GAME_FEATURE_LOOKTYPE_U16);
	}
	if(clientVersion >= 780)
	{
		enableGameFeature(GAME_FEATURE_NEWFLUIDS);
		enableGameFeature(GAME_FEATURE_MESSAGE_LEVEL);
		enableGameFeature(GAME_FEATURE_PLAYERICONS_U16);
		enableGameFeature(GAME_FEATURE_ADDONS);
		enableGameFeature(GAME_FEATURE_STAMINA);
		enableGameFeature(GAME_FEATURE_NEWOUTFITS);
	}
	if(clientVersion >= 790)
		enableGameFeature(GAME_FEATURE_WRITABLE_DATE);
	if(clientVersion >= 820)
		enableGameFeature(GAME_FEATURE_NPC_INTERFACE);
	if(clientVersion >= 830)
	{
		enableGameFeature(GAME_FEATURE_CHECKSUM);
		enableGameFeature(GAME_FEATURE_ACCOUNT_NAME);
	}
	if(clientVersion >= 840)
	{
		enableGameFeature(GAME_FEATURE_DOUBLE_CAPACITY);
		enableGameFeature(GAME_FEATURE_SERVER_SENDFIRST);
	}
	if(clientVersion >= 841)
	{
		disableGameFeature(GAME_FEATURE_UPDATE_TILE);
		enableGameFeature(GAME_FEATURE_TILE_ADDTHING_STACKPOS);
	}
	if(clientVersion >= 854)
		enableGameFeature(GAME_FEATURE_CREATURE_EMBLEM);
	if(clientVersion >= 860)
	{
		enableGameFeature(GAME_FEATURE_ATTACK_SEQUENCE);
		enableGameFeature(GAME_FEATURE_MOUNTS);
		enableGameFeature(GAME_FEATURE_EFFECTS_U16);
		enableGameFeature(GAME_FEATURE_DISTANCEEFFECTS_U16);
		enableGameFeature(GAME_FEATURE_DOUBLE_HEALTH);
		enableGameFeature(GAME_FEATURE_OFFLINE_TRAINING);
		enableGameFeature(GAME_FEATURE_BASE_SKILLS);
		enableGameFeature(GAME_FEATURE_BASE_SKILL_U16);
		enableGameFeature(GAME_FEATURE_ADDITIONAL_SKILLS);
		enableGameFeature(GAME_FEATURE_FRAMEGROUPS);
		enableGameFeature(GAME_FEATURE_ENHANCED_ANIMATIONS);
		enableGameFeature(GAME_FEATURE_EXTENDED_CLIENT_PING);
		enableGameFeature(GAME_FEATURE_EXTENDED_SPRITES);
		enableGameFeature(GAME_FEATURE_DOUBLE_PLAYER_GOODS_MONEY);
		enableGameFeature(GAME_FEATURE_CREATURE_ICONS);
		enableGameFeature(GAME_FEATURE_PURSE_SLOT);
		enableGameFeature(GAME_FEATURE_PREY);
	}
	if(clientVersion >= 862)
		enableGameFeature(GAME_FEATURE_DEATH_PENALTY);
	if(clientVersion >= 870)
	{
		enableGameFeature(GAME_FEATURE_MOUNTS);
		enableGameFeature(GAME_FEATURE_DOUBLE_EXPERIENCE);
		enableGameFeature(GAME_FEATURE_SPELL_LIST);
	}
	if(clientVersion >= 872)
		enableGameFeature(GAME_FEATURE_CHAT_PLAYERLIST);
	if(clientVersion >= 910)
	{
		enableGameFeature(GAME_FEATURE_TOTAL_CAPACITY);
		enableGameFeature(GAME_FEATURE_BASE_SKILLS);
		enableGameFeature(GAME_FEATURE_REGENERATION_TIME);
		enableGameFeature(GAME_FEATURE_ITEM_ANIMATION_PHASES);
		enableGameFeature(GAME_FEATURE_ENVIRONMENT_EFFECTS);
		enableGameFeature(GAME_FEATURE_NPC_NAME_ON_TRADE);
	}
	if(clientVersion >= 940)
		enableGameFeature(GAME_FEATURE_MARKET);
	if(clientVersion >= 953)
		enableGameFeature(GAME_FEATURE_PING);
	if(clientVersion >= 953 && clientVersion < 1080)
		enableGameFeature(GAME_FEATURE_PURSE_SLOT);
	if(clientVersion >= 960)
		enableGameFeature(GAME_FEATURE_OFFLINE_TRAINING);
	if(fileVersion >= 960)
		enableGameFeature(GAME_FEATURE_EXTENDED_SPRITES);
	if(clientVersion >= 961)
		enableGameFeature(GAME_FEATURE_LOOKATCREATURE);
	if(clientVersion >= 963)
		enableGameFeature(GAME_FEATURE_ADDITIONAL_VIPINFO);
	if(clientVersion >= 971)
	{
		enableGameFeature(GAME_FEATURE_PREVIEW_STATE);
		enableGameFeature(GAME_FEATURE_CLIENT_VERSION);
	}
	if(clientVersion >= 980)
	{
		enableGameFeature(GAME_FEATURE_KEEP_CONNECTION_AFTER_DEATH);
		enableGameFeature(GAME_FEATURE_LOGIN_PENDING);
		enableGameFeature(GAME_FEATURE_VIP_STATUS);
		enableGameFeature(GAME_FEATURE_NEWSPEED_LAW);
	}
	if(clientVersion >= 984)
	{
		enableGameFeature(GAME_FEATURE_BROWSEFIELD);
		enableGameFeature(GAME_FEATURE_CONTAINER_PAGINATION);
	}
	if(clientVersion >= 1000)
	{
		enableGameFeature(GAME_FEATURE_PVP_MODE);
		enableGameFeature(GAME_FEATURE_ITEM_MARK);
		enableGameFeature(GAME_FEATURE_CREATURE_MARK);
		enableGameFeature(GAME_FEATURE_CREATURE_TYPE);
	}
	if(clientVersion >= 1035)
		enableGameFeature(GAME_FEATURE_DOUBLE_SKILLS);
	if(clientVersion >= 1036)
	{
		enableGameFeature(GAME_FEATURE_CREATURE_ICONS);
		enableGameFeature(GAME_FEATURE_HIDE_NPC_NAMES);
	}
	if(clientVersion >= 1038)
		enableGameFeature(GAME_FEATURE_PREMIUM_EXPIRATION);
	if(fileVersion >= 1050)
		enableGameFeature(GAME_FEATURE_ENHANCED_ANIMATIONS);
	if(clientVersion >= 1053)
		enableGameFeature(GAME_FEATURE_UNJUSTIFIED_POINTS);
	if(clientVersion >= 1054)
		enableGameFeature(GAME_FEATURE_EXPERIENCE_BONUS);
	if(clientVersion >= 1055)
		enableGameFeature(GAME_FEATURE_DEATH_TYPE);
	if(fileVersion >= 1057)
		enableGameFeature(GAME_FEATURE_FRAMEGROUPS);
	if(clientVersion >= 1061)
		enableGameFeature(GAME_FEATURE_RENDER_INFORMATION);
	if(clientVersion >= 1071)
		enableGameFeature(GAME_FEATURE_CONTENT_REVISION);
	if(clientVersion >= 1072)
		enableGameFeature(GAME_FEATURE_AUTHENTICATOR);
	if(clientVersion >= 1074)
		enableGameFeature(GAME_FEATURE_SESSIONKEY);
	if(clientVersion >= 1076)
		enableGameFeature(GAME_FEATURE_EQUIP_HOTKEY);
	if(clientVersion >= 1080)
		enableGameFeature(GAME_FEATURE_STORE);
	if(clientVersion >= 1092)
	{
		enableGameFeature(GAME_FEATURE_WRAPPABLE);
		enableGameFeature(GAME_FEATURE_STORE_INBOX);
		enableGameFeature(GAME_FEATURE_STORE_SERVICETYPE);
	}
	if(clientVersion >= 1093)
		enableGameFeature(GAME_FEATURE_STORE_HIGHLIGHTS);
	if(clientVersion >= 1094)
		enableGameFeature(GAME_FEATURE_ADDITIONAL_SKILLS);
	if(clientVersion >= 1097)
	{
		enableGameFeature(GAME_FEATURE_DETAILED_EXPERIENCE_BONUS);
		enableGameFeature(GAME_FEATURE_STORE_HIGHLIGHTS2);
	}
	if(fileVersion >= 1100)
		enableGameFeature(GAME_FEATURE_NEWFILES_STRUCTURE);
	if(clientVersion >= 1102)
	{
		enableGameFeature(GAME_FEATURE_CLIENT_SENDSERVERNAME);
		enableGameFeature(GAME_FEATURE_PREY);
		enableGameFeature(GAME_FEATURE_IMBUING);
	}
	if(clientVersion >= 1110)
	{
		enableGameFeature(GAME_FEATURE_VIP_GROUPS);
		enableGameFeature(GAME_FEATURE_INSPECTION);
	}
	if(clientVersion >= 1111)
	{
		disableGameFeature(GAME_FEATURE_CHECKSUM);
		enableGameFeature(GAME_FEATURE_PROTOCOLSEQUENCE);
	}
	if(clientVersion >= 1120)
	{
		enableGameFeature(GAME_FEATURE_BLESS_DIALOG);
		enableGameFeature(GAME_FEATURE_QUEST_TRACKER);
	}
	if(clientVersion >= 1130)
		enableGameFeature(GAME_FEATURE_GAMETIME);
	if(clientVersion >= 1132)
		enableGameFeature(GAME_FEATURE_COMPEDIUM);
	if(clientVersion >= 1140)
	{
		disableGameFeature(GAME_FEATURE_PLAYERICONS_U16);
		enableGameFeature(GAME_FEATURE_PLAYERICONS_U32);
		enableGameFeature(GAME_FEATURE_REWARD_WALL);
		enableGameFeature(GAME_FEATURE_ANALYTICS);
	}
	if(clientVersion >= 1150)
	{
		enableGameFeature(GAME_FEATURE_QUICK_LOOT);
		enableGameFeature(GAME_FEATURE_EXTENDED_CAPACITY);
		enableGameFeature(GAME_FEATURE_CYCLOPEDIA_MONSTERS);
	}
	if(clientVersion >= 1180)
	{
		enableGameFeature(GAME_FEATURE_STASH);
		enableGameFeature(GAME_FEATURE_CYCLOPEDIA_MAPANDDETAILS);
	}
	if(clientVersion >= 1185)
	{
		disableGameFeature(GAME_FEATURE_ENVIRONMENT_EFFECTS);
		disableGameFeature(GAME_FEATURE_ITEM_MARK);
	}
	if(clientVersion >= 1200)
		enableGameFeature(GAME_FEATURE_DOUBLE_PERCENT_SKILLS);
	if(clientVersion >= 1215)
		enableGameFeature(GAME_FEATURE_TOURNAMENTS);
	if(clientVersion >= 1220)
		enableGameFeature(GAME_FEATURE_ACCOUNT_EMAIL);
}

void Game::setGameFeature(GameFeatures feature, bool enabled)
{
	if(feature < GAME_FEATURE_FIRST || feature >= GAME_FEATURE_LAST)
		return;

	if(getProtocolFeatureManager().isFeatureLocked(feature))
	{
		UTIL_protocolDebugLog("features", "[Features] Runtime change ignored for locked feature id=%u", SDL_static_cast(Uint32, feature));
		return;
	}

	m_gameFeatures.set(feature, enabled);
}

void Game::forceGameFeature(GameFeatures feature, bool enabled)
{
	if(feature >= GAME_FEATURE_FIRST && feature < GAME_FEATURE_LAST)
		m_gameFeatures.set(feature, enabled);
}

bool Game::enableGameFeatureByName(const std::string& featureName)
{
	return getProtocolFeatureManager().enableFeatureByName(featureName);
}

bool Game::disableGameFeatureByName(const std::string& featureName)
{
	return getProtocolFeatureManager().disableFeatureByName(featureName);
}

bool Game::hasGameFeatureByName(const std::string& featureName) const
{
	return getProtocolFeatureManager().hasFeatureByName(featureName);
}

bool Game::loadFeatureProfile(const std::string& profileName)
{
	if(g_engine.isIngame())
	{
		UTIL_protocolDebugLog("features", "%s", "[Features] Cannot change profile while connected. Disconnect first.");
		return false;
	}
	return getProtocolFeatureManager().applyProfile(profileName, g_clientVersion, g_clientVersion);
}

void Game::processGMActions(std::vector<Uint8> privileges)
{
	(void)privileges;
}

void Game::processLoginWait(const std::string& message, Uint8 time)
{
	(void)message;
	(void)time;
}

void Game::processDeath(Uint8 deathType, Uint8 penalty)
{
	processTextMessage(MessageLogin, "You are dead.");
	UTIL_deathWindow(deathType, penalty);
}

void Game::processContainerOpen(Uint8 containerId, ItemUI* item, const std::string& name, Uint8 capacity, bool hasParent, bool canUseDepotSearch, bool isUnlocked, bool hasPages, Uint16 containerSize, Uint16 firstIndex, std::vector<ItemUI*>& itemVector)
{
	if(containerId >= GAME_MAX_CONTAINERS)
	{
		// Servers without the fix send window 255 when an overfull locker near us loses an item
		delete item;
		for(std::vector<ItemUI*>::iterator it = itemVector.begin(), end = itemVector.end(); it != end; ++it)
			delete (*it);

		itemVector.clear();
		return;
	}

	const bool refresh = m_containerRefreshPending[containerId];
	processContainerClose(containerId);
	m_containers[containerId] = new Container(containerId, item, name, capacity, hasParent, canUseDepotSearch, isUnlocked, hasPages, containerSize, firstIndex);
	m_containers[containerId]->setItems(itemVector);
	UTIL_createContainerWindow(containerId, refresh);
}

void Game::processContainerClose(Uint8 containerId)
{
	//Don't bother with ui - window will be automatically deleted or keeped(we need to maintain position if possible)
	if(containerId >= GAME_MAX_CONTAINERS)
		return;

	m_containerRefreshPending[containerId] = false;
	if(m_containers[containerId])
	{
		delete m_containers[containerId];
		m_containers[containerId] = NULL;
	}
}

void Game::processContainerAddItem(Uint8 containerId, Uint16 slot, ItemUI* item)
{
	if(findContainer(containerId))
		m_containers[containerId]->addItem(slot, item);
	else
		delete item;
}

void Game::processContainerTransformItem(Uint8 containerId, Uint16 slot, ItemUI* item)
{
	if(findContainer(containerId))
		m_containers[containerId]->transformItem(slot, item);
	else
		delete item;
}

void Game::processContainerRemoveItem(Uint8 containerId, Uint16 slot, ItemUI* lastItem)
{
	if(findContainer(containerId))
		m_containers[containerId]->removeItem(slot, lastItem);
	else
		delete lastItem;
}

void Game::processTransformInventoryItem(Uint8 slot, ItemUI* item)
{
	if(m_inventoryItem[slot])
		delete m_inventoryItem[slot];
	m_inventoryItem[slot] = item;
	if(item)
	{
		Position position = Position(0xFFFF, SDL_static_cast(Uint16, slot) + 1, 0);
		item->setCurrentPosition(position);
	}
	UTIL_updateShopWindow();
}

void Game::processTradeOwn(const std::string& name, std::vector<ItemUI*>& itemVector)
{
	UTIL_createTradeWindow(false, name, SDL_reinterpret_cast(void*, &itemVector));
}

void Game::processTradeCounter(const std::string& name, std::vector<ItemUI*>& itemVector)
{
	UTIL_createTradeWindow(true, name, SDL_reinterpret_cast(void*, &itemVector));
}

void Game::processTradeClose()
{
	UTIL_closeTradeWindow();
}

void Game::processNPCTradeOpen(const std::string& name, Uint16 currencyId, std::vector<NPCTradeItems>& npcItems)
{
	UTIL_createShopWindow(name, currencyId, SDL_reinterpret_cast(void*, &npcItems));
}

void Game::processNPCTradeGoods(Uint64 playerMoney, NPCTradeGoods& npcGoods)
{
	UTIL_goodsShopWindow(playerMoney, SDL_reinterpret_cast(void*, &npcGoods));
}

void Game::processNPCTradeClose()
{
	UTIL_closeShopWindow();
}

void Game::processEditTextWindow(Uint32 windowId, ItemUI* item, Uint16 maxLen, const std::string& text, const std::string& writer, const std::string& date)
{
	UTIL_createReadWriteWindow(windowId, SDL_reinterpret_cast(void*, item), maxLen, text, writer, date);
}

void Game::processEditHouseWindow(Uint8 doorId, Uint32 windowId, const std::string& text)
{
	UTIL_createReadWriteWindow(doorId, windowId, text);
}

void Game::processTextMessage(MessageMode mode, const std::string& text, Uint32 channelId)
{
	switch(mode)
	{
		case MessageChannelManagement:
		{
			size_t pos1, pos2;
			std::string speaker;
			if((pos1 = text.find(" invites you to ", 0)) != std::string::npos)
				speaker = text.substr(0, pos1);
			else if((pos1 = text.find("You have been excluded from the channel ", 0)) != std::string::npos && (pos2 = text.find("'s Channel.", 0)) != std::string::npos)
				speaker = text.substr(pos1 + 40, pos2 - pos1 - 40);

			//check white list and black list
			if(UTIL_onWhiteList(speaker) || !UTIL_onBlackList(speaker))
			{
				Channel* channel = g_chat.getChannel(channelId);
				if(channel)
					g_chat.addChannelMessage(channelId, mode, 0, "", 0, text, time(NULL));
				else
					processTextMessage(MessageLook, text);
			}
			else
				g_chat.ignoreListEvent();
		}
		break;
		case MessageGuild:
		case MessagePartyManagement:
		case MessageParty:
		{
			Channel* channel = g_chat.getChannel(channelId);
			if(channel)
				g_chat.addChannelMessage(channelId, mode, 0, "", 0, text, time(NULL));
			else
				processTextMessage(MessageLook, text);
		}
		break;
		case MessageWarning:
		{
			// Red messages share the queue below the middle of the screen with the white ones and the
			// gamemasters', as in the original client; only green messages are shown above it
			g_map.addOnscreenText(ONSCREEN_MESSAGE_CENTER_LOW, mode, text);
			g_chat.addChannelMessage(CHANNEL_ID_SERVERLOG, mode, 0, "", 0, text, time(NULL));
		}
		break;
		case MessageFailure:
			g_map.addOnscreenText(ONSCREEN_MESSAGE_BOTTOM, mode, text);
			break;
		case MessageLogin:
		case MessageTutorialHint:
		case MessageBeyondLast:
		{
			g_map.addOnscreenText(ONSCREEN_MESSAGE_BOTTOM, mode, text);
			if(g_engine.hasShowEventMessages())
				g_chat.addChannelMessage(CHANNEL_ID_SERVERLOG, mode, 0, "", 0, text, time(NULL));
		}
		break;
		case MessageGame:
		case MessageReport:
		case MessageThankyou:
		{
			g_map.addOnscreenText(ONSCREEN_MESSAGE_CENTER_LOW, mode, text);
			if(g_engine.hasShowEventMessages())
				g_chat.addChannelMessage(CHANNEL_ID_SERVERLOG, mode, 0, "", 0, text, time(NULL));
		}
		break;
		case MessageStatus:
		{
			g_map.addOnscreenText(ONSCREEN_MESSAGE_BOTTOM, mode, text);
			if(g_engine.hasShowStatusMessages())
				g_chat.addChannelMessage(CHANNEL_ID_SERVERLOG, mode, 0, "", 0, text, time(NULL));
		}
		break;
		case MessageLook:
		case MessageLoot:
		case MessageTradeNpc:
		case MessageHotkeyUse:
		{
			g_map.addOnscreenText(ONSCREEN_MESSAGE_CENTER_HIGH, mode, text);
			if(g_engine.hasShowInfoMessages())
				g_chat.addChannelMessage(CHANNEL_ID_SERVERLOG, mode, 0, "", 0, text, time(NULL));
		}
		break;
		case MessageMarket://TODO: use real market message
			UTIL_messageBox("Market Message", text);
			break;
		case MessageDamageDealed:
		case MessageDamageReceived:
		case MessageHeal:
		case MessageMana:
		case MessageExp:
		{
			if(g_engine.hasShowStatusMessages())
				g_chat.addChannelMessage(CHANNEL_ID_SERVERLOG, mode, 0, "", 0, text, time(NULL));
		}
		break;
		case MessageDamageOthers:
		case MessageHealOthers:
		case MessageExpOthers:
		{
			if(g_engine.hasShowStatusOthersMessages())
				g_chat.addChannelMessage(CHANNEL_ID_SERVERLOG, mode, 0, "", 0, text, time(NULL));
		}
		break;
		case MessagePrivateFrom:
		case MessageMonsterSay:
		case MessageMonsterYell:
		case MessageBarkLow:
		case MessageBarkLoud:
		case MessageRed:
		case MessageBlue:
			g_chat.addChannelMessage(CHANNEL_ID_DEFAULT, mode, 0, "", 0, text, time(NULL));
			break;
		case MessageGamemasterBroadcast:
		case MessageGamemasterPrivateFrom:
		case MessageGameHighlight:
			g_chat.addChannelMessage(CHANNEL_ID_SERVERLOG, mode, 0, "", 0, text, time(NULL));
			break;
	}
}

void Game::processWalkCancel(Direction direction)
{
	Creature* player = g_map.getLocalCreature();

	// Taking over a map walk with a movement key. Servers that queue a player's steps the way the
	// original game server did (e.g. TVP) handle the stop sent by stopAutoWalk() only at their next
	// walk tick, so the key's first step usually arrives while the rest of the map walk is still
	// queued. The server then drops those steps, answers with this cancel (facing the old way) and
	// queues the step it was just asked for. So this cancel is about the abandoned walk, not about
	// the step now sliding: that one is confirmed a moment later. Cutting it here made the
	// character twitch back and turn towards the old route before walking on. Only a cancel that
	// arrives while that very step is still an unconfirmed prewalk is skipped; every other cancel
	// is handled as before.
	m_stopWalkPending = false;
	if(m_takeoverWalkStartTime != 0)
	{
		bool takeoverStep = (player && player->isPreWalking() && player->getWalkStartTime() == m_takeoverWalkStartTime);
		m_takeoverWalkStartTime = 0;
		if(takeoverStep)
			return;
	}

	// An action sent while walking (an attack, a use, a move, a spell, chat...). Servers that queue a
	// player's actions the way the original game server did (e.g. TVP) drop the walk for it and queue
	// the action, plus a walk of their own when the action is out of reach (going to the rope spot
	// before roping up). A walk request that reaches the server too soon would wipe that queue, so
	// nothing is re-sent right away.
	if(m_actionCancelUntil != 0)
	{
		bool actionCancel = (SDL_static_cast(Sint32, m_actionCancelUntil - g_frameTime) > 0);
		m_actionCancelUntil = 0;
		if(actionCancel)
		{
			// A route that stops in front of a square too high to step up on has no destination left
			if(!m_actionEndsWalk && m_autoWalkDestination.x == 0xFFFF && m_heightBlockStopPos.x != 0xFFFF)
				m_autoWalkDestination = m_heightBlockStopPos;

			m_autoWalkDirections.clear();
			m_limitWalkDestination.x = 0xFFFF;
			m_heightBlockStopPos.x = 0xFFFF;

			// A spell, chat or something done in the backpack only interrupts the walk: the step on
			// screen goes on sliding, and as soon as the server has done the action it is sent again
			// together with the rest of the route (Game::update). The original client ends a map walk
			// here; players found that walking while casting was not fluid.
			if(m_autoWalkDestination.x != 0xFFFF || (!m_actionEndsWalk && player && player->isPreWalking()))
			{
				Uint32 settled = m_actionSentTime + ACTION_SETTLE_TIME;
				m_walkRetryTime = (SDL_static_cast(Sint32, settled - g_frameTime) > 0 ? settled : g_frameTime);
				m_walkRetryAfterAction = true;
				return;
			}

			m_autoWalkClicked = false;
			m_walkRetryTime = 0;
			m_walkRetryAfterAction = false;
			if(player)
			{
				player->turnDirection(direction);
				if(player->isPreWalking())
					player->stopMove();
			}
			return;
		}
	}

	// === Walk-cancel retry system ===
	// Extends the resend fix (719f6cd) with a scheduled, resynced retry so a multi-step auto-walk
	// survives the cancel too. Parts of the system (grep m_walkRetryTime to find them all):
	//   game.h                        - Uint32 m_walkRetryTime + void update()
	//   Game::update()               - fires the retry once the cooldown elapses (game.cpp)
	//   Game::checkLocalCreatureMovement() - suppression guard at the top
	//   Game::stopAutoWalk()         - clears a pending retry on manual override
	//   Engine::update()             - per-frame g_game.update() call (engine.cpp)
	// Rationale: on servers that cancel/wipe the walk queue whenever an action is performed
	// mid-walk (e.g. TVP-style servers, where ANY action does this), the stock synchronous
	// startAutoWalk() below re-pathed from a not-yet-settled position and produced a visible
	// freeze-then-jump; 719f6cd alone re-requests only the current step, so the rest of the
	// wiped path was lost (walks died 1-2 steps after an action). This hybrid re-requests the
	// in-flight step to keep the animation seamless AND re-paths the remaining route ~50ms later.
	// The delay length is not the safety mechanism -- Game::update()'s busy-check is; 50ms is
	// simply a floor tuned against a 10ms server action cooldown. If your target server rarely
	// cancels walks you can revert to the stock synchronous startAutoWalk() calls below and drop
	// the other m_walkRetryTime sites, keeping just the 719f6cd resend above them.
	if(m_autoWalkDestination.x != 0xFFFF)
		m_walkRetryTime = g_frameTime + 50;

	if(player)
	{
		if(player->isPreWalking() && direction != DIRECTION_INVALID && player->getWalkDirection() == direction && player->getWalkStartTime() != m_resentWalkStartTime)
		{
			// Only once per step: a step the server refuses outright (a wall, a closed door) would
			// otherwise bounce cancel -> resend -> cancel for as long as the prewalk lasts
			m_resentWalkStartTime = player->getWalkStartTime();
			// The cancelled step is a still-unconfirmed prewalk in the same direction the server
			// cancelled: instead of cutting the slide, immediately re-request that single step
			// (719f6cd). By the time the resend arrives the interrupting action is usually done,
			// so the already-playing slide becomes retroactively confirmed -- no visual cut.
			// No stopMove and no turnDirection here: the slide keeps playing toward the tile we
			// just re-requested. Unlike 719f6cd there is no early return -- the retry and the
			// give-up bookkeeping below stay armed, which is what recovers the rest of an
			// auto-walk whose queue the server wiped.
			sendWalk(direction);
		}
		else
		{
			player->turnDirection(direction);

			// Creature::move() only updates m_position (via Tile::addThing) when preMove is false --
			// a prewalk step is purely a cosmetic slide with no backing tile/position confirmation.
			// Letting a cancelled prewalk "finish naturally" plays out a ghost animation into a tile
			// the game state never actually moved to; the next retry then computes its path from the
			// real (unmoved) position and the render has to reconcile -- a visible snap-back. So on
			// a direction mismatch (server cancelled us into a different facing than our predicted
			// step), a still-unconfirmed prewalk gets cut immediately; an already-server-confirmed
			// step (isWalking() true, isPreWalking() false) finishes smoothly.
			if(player->isPreWalking())
				player->stopMove();
		}
	}

	if(m_autoWalkDestination.x != 0xFFFF)
	{
		Position& pos = g_map.getCentralPosition();
		if(pos == m_lastCancelWalkPos)
		{
			++m_cancelWalkCounter;
			if(m_cancelWalkCounter >= MAX_CANCEL_WALK_BEFORE_STOP_AUTOWALK)
			{
				stopAutoWalk();
				m_cancelWalkCounter = 0;
			}
			// else: retry already scheduled above via m_walkRetryTime
		}
		else
		{
			m_lastCancelWalkPos = pos;
			m_cancelWalkCounter = 0;
			// retry already scheduled above via m_walkRetryTime
		}
	}
}

void Game::processWalkWait(Uint16 walkTime)
{
	Creature* player = g_map.getLocalCreature();
	if(player)
		player->addWalkTime(SDL_static_cast(Uint32, walkTime));
}

void Game::processOutfits(Uint16 lookType, Uint8 lookHead, Uint8 lookBody, Uint8 lookLegs, Uint8 lookFeet, Uint8 lookAddons, Uint16 lookMount, std::vector<OutfitDetail>& outfits, std::vector<MountDetail>& mounts)
{
	UTIL_createOutfitWindow(lookType, lookHead, lookBody, lookLegs, lookFeet, lookAddons, lookMount, outfits, mounts);
}

void Game::processTutorialHint(Uint8 tutorialId)
{
	UTIL_createTutorialHint(SDL_static_cast(Uint32, tutorialId));
}

void Game::processCancelTarget(Uint32 sequence)
{
	if(sequence == 0 || sequence == m_sequence)
	{
		m_attackId = 0;
		m_followId = 0;
	}
}

void Game::processSpellDelay(Uint8 spellId, Uint32 delay)
{
	(void)spellId;
	(void)delay;
}

void Game::processSpellGroupDelay(Uint8 groupId, Uint32 delay)
{
	(void)groupId;
	(void)delay;
}

void Game::processMultiUseDelay(Uint32 delay)
{
	(void)delay;
}

void Game::processPlayerModes(Uint8 fightMode, Uint8 chaseMode, Uint8 safeMode, Uint8 pvpMode)
{
	g_engine.setAttackMode(fightMode);
	g_engine.setChaseMode(chaseMode);
	g_engine.setSecureMode(safeMode);
	g_engine.setPvpMode(pvpMode);
}

void Game::processTalk(const std::string& name, Uint32 statementId, Uint16 playerLevel, MessageMode mode, std::string& text, Uint32 channelId, const Position& position)
{
	switch(mode)
	{
		case MessageSay:
		case MessageWhisper:
		case MessageSpell:
		{
			if(UTIL_onWhiteList(name) || !UTIL_onBlackList(name))
			{
				g_map.addStaticText(position, name, mode, text);
				g_chat.addChannelMessage(CHANNEL_ID_DEFAULT, mode, statementId, name, playerLevel, text, time(NULL));
			}
			else
				g_chat.ignoreListEvent();
		}
		break;
		case MessageYell:
		{
			if(UTIL_onWhiteList(name) || (!g_engine.getIgnoreYellingMessages() && !UTIL_onBlackList(name)))
			{
				g_map.addStaticText(position, name, mode, text);
				g_chat.addChannelMessage(CHANNEL_ID_DEFAULT, mode, statementId, name, playerLevel, text, time(NULL));
			}
			else
				g_chat.ignoreListEvent();
		}
		break;
		case MessageMonsterSay:
		case MessageMonsterYell:
		case MessageBarkLow:
		case MessageBarkLoud:
			g_map.addStaticText(position, name, mode, text);
			break;
		case MessageNpcFrom:
		case MessageNpcFromBlock:
		{
			UTIL_replaceString(text, "{", "\x0E\x20\xA0\xFF");
			UTIL_replaceString(text, "}", "\x0F");
			if(mode != MessageNpcFromBlock)//TODO: add MessageNpcFromBlock mode to static texts
				g_map.addStaticText(position, name, mode, text);

			g_chat.addChannelMessage(CHANNEL_ID_NPC, mode, statementId, name, playerLevel, text, time(NULL));
		}
		break;
		case MessageChannel:
		case MessageChannelManagement:
		case MessageChannelHighlight:
		case MessageGamemasterChannel:
			g_chat.addChannelMessage(channelId, mode, statementId, name, playerLevel, text, time(NULL));
			break;
		case MessageRVRAnswer:
			//A gamemaster's answer to our own report
			g_chat.addChannelMessage(CHANNEL_ID_RVR, mode, statementId, name, playerLevel, text, time(NULL));
			break;
		case MessageRVRContinue:
			//Gamemaster: the player whose report we handle writes again
			g_chat.addChannelMessage(g_chat.getReportChannel(name), mode, statementId, name, playerLevel, text, time(NULL));
			break;
		case MessageRVRChannel:
			//Gamemaster: a waiting report for the list; the number is how many seconds ago it was made
			g_chat.addChannelMessage(g_chat.getRuleViolationQueue(), mode, statementId, name, playerLevel, text, time(NULL) - SDL_static_cast(time_t, channelId));
			break;
		case MessagePrivateFrom:
		{
			if(UTIL_onWhiteList(name) || (!g_engine.getIgnorePrivateMessages() && !UTIL_onBlackList(name)))
			{
				if(g_engine.hasShowPrivateMessages())
					g_map.addOnscreenText(ONSCREEN_MESSAGE_TOP, mode, name + ":\n" + text, text.length());

				Channel* privateChannel = g_chat.getPrivateChannel(name);
				if(privateChannel)
					g_chat.addChannelMessage(privateChannel->channelId, mode, statementId, name, playerLevel, text, time(NULL));
				else
					g_chat.addChannelMessage(CHANNEL_ID_DEFAULT, mode, statementId, name, playerLevel, text, time(NULL));
			}
			else
				g_chat.ignoreListEvent();
		}
		break;
		case MessageGamemasterBroadcast:
		{
			g_map.addOnscreenText(ONSCREEN_MESSAGE_CENTER_LOW, mode, name + ":\n" + text, text.length());
			g_chat.addChannelMessage(CHANNEL_ID_SERVERLOG, mode, statementId, name, playerLevel, text, time(NULL));
		}
		break;
		case MessageGamemasterPrivateFrom:
		{
			// shown in the middle with the gamemasters' broadcasts, as in the original client
			g_map.addOnscreenText(ONSCREEN_MESSAGE_CENTER_LOW, mode, name + ":\n" + text, text.length());
			Channel* privateChannel = g_chat.getPrivateChannel(name);
			if(privateChannel)
				g_chat.addChannelMessage(privateChannel->channelId, mode, statementId, name, playerLevel, text, time(NULL));
			else
				g_chat.addChannelMessage(CHANNEL_ID_SERVERLOG, mode, statementId, name, playerLevel, text, time(NULL));
		}
		break;
		default: break;
	}
}

void Game::processChannelList(std::vector<ChannelDetail>& channels)
{
	UTIL_createChannels(channels);
}

void Game::processOpenChannel(Uint16 channelId, const std::string& channelName)
{
	//A channel joined again at login (as the original client does): its tab is normally up already
	//(put up at login), and Default stays in front
	if(g_chat.takeRejoin(channelId))
	{
		Channel* channel = g_chat.getChannel(SDL_static_cast(Uint32, channelId));
		if(!channel)
			g_chat.openChannel(SDL_static_cast(Uint32, channelId), channelName);
		else if(channel->channelName != channelName)
			channel->channelName = channelName;
		return;
	}

	g_chat.openChannel(SDL_static_cast(Uint32, channelId), channelName);
	g_chat.setCurrentChannel(SDL_static_cast(Uint32, channelId));
}

void Game::processOpenPrivateChannel(const std::string& receiver)
{
	g_chat.openPrivateChannel(receiver);
}

void Game::processRuleViolationQueue(Uint16 channelId)
{
	g_chat.openRuleViolationQueue(SDL_static_cast(Uint32, channelId));
}

void Game::processRuleViolationRemove(const std::string& name)
{
	g_chat.removeRuleViolationReport(name);
}

void Game::processRuleViolationCancel(const std::string& name)
{
	g_chat.finishRuleViolationReport(name);
}

void Game::processRuleViolationLock()
{
	//A gamemaster closed our rule violation report; shown in its tab only, as in the 7.72 client
	g_chat.addChannelMessage(CHANNEL_ID_RVR, MessageWarning, 0, "", 0, "Your request has been closed.", time(NULL));
}

void Game::processOpenOwnPrivateChannel(Uint16 channelId, const std::string& channelName)
{
	g_chat.setOwnPrivateChannel(SDL_static_cast(Uint32, channelId));
	g_chat.openChannel(SDL_static_cast(Uint32, channelId), channelName);
	g_chat.setCurrentChannel(SDL_static_cast(Uint32, channelId));
}

void Game::processCloseChannel(Uint16 channelId)
{
	g_chat.closeChannel(SDL_static_cast(Uint32, channelId));
}

void Game::processQuestLog(Uint32 questId, std::vector<QuestLogDetail>& questLogElements)
{
	UTIL_createQuestLog(questId, questLogElements);
}

void Game::processQuestLine(Uint16 questId, std::vector<QuestLineDetail>& questLineElements)
{
	UTIL_createQuestine(questId, questLineElements);
}

void Game::processVipGroups(std::vector<VipGroups>& groups, Uint8 createGroupsLeft)
{
	UTIL_changeVipGroups(groups, createGroupsLeft);
}

void Game::processVipAdd(Uint32 playerGUID, const std::string& playerName, const std::string& description, Uint32 iconId, bool notifyLogin, Uint8 status, std::vector<Uint8>& groups)
{
	UTIL_addVipPlayer(playerGUID, playerName, description, iconId, notifyLogin, status, groups);
}

void Game::processVipStatusChange(Uint32 playerGUID, Uint8 status)
{
	UTIL_changeVipStatus(playerGUID, status);
}

void Game::processModalWindow(Uint32 windowId, bool priority, const std::string& title, const std::string& message, Uint8 enterButtonId, Uint8 escapeButtonId, std::vector<std::pair<std::string, Uint8>>& buttons, std::vector<std::pair<std::string, Uint8>>& choices)
{
	UTIL_createModalDialog(windowId, priority, title, message, enterButtonId, escapeButtonId, buttons, choices);
}

void Game::sendEnterGame()
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendEnterGame();
	}
}

void Game::sendLogout()
{
	if(g_player.isPlaying())
	{
		//Logging out of a recording ends it
		g_player.requestStop();
		return;
	}

	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
		{
			game->sendLogout();
			if(!m_logoutWaiting)
			{
				m_logoutWaiting = true;
				m_logoutTime = 0;
				m_logoutReceivedCount = g_connection->getReceivedCount();
			}
		}
	}
}

void Game::checkServerAnswers()
{
	//When the server stopped answering, the game used to stand still without a word and the client had
	//to be closed: the logout waits for the server to end the connection
	if(!g_engine.isIngame() || !g_connection || g_connection->getConnectionStatus() != CONNECTION_STATE_CONNECTED)
		return;

	ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
	if(!game)
		return;

	Uint32 silentTime = g_connection->getSilentTime();
	if(silentTime < SERVER_SILENT_ASK)
		m_serverAsked = false;
	else if(!m_serverAsked)
	{
		m_serverAsked = true;
		game->sendPing(true);
	}

	if(m_serverSilent && silentTime < SERVER_SILENT_ASK)
	{
		m_serverSilent = false;
		g_chat.addChannelMessage(CHANNEL_ID_DEFAULT, MessageStatus, 0, std::string(), 0, "The server answers again.", time(NULL));
	}
	else if(!m_serverSilent && silentTime >= SERVER_SILENT_NOTICE && game->isPingUnanswered())
	{
		m_serverSilent = true;
		g_chat.addChannelMessage(CHANNEL_ID_DEFAULT, MessageStatus, 0, std::string(), 0, "The server has stopped answering. You can wait, or log out to return to the character list.", time(NULL));
	}

	if(m_logoutWaiting)
	{
		m_logoutTime += UTIL_min<Uint32>(g_frameDiff, 250);
		if(g_connection->getReceivedCount() != m_logoutReceivedCount)
			m_logoutWaiting = false; //it is there: it ends the connection itself, or said why we can't log out
		else if(m_serverSilent || m_logoutTime >= LOGOUT_ANSWER_TIMEOUT)
		{
			m_logoutWaiting = false;
			g_connection->closeConnection();
		}
	}
}

void Game::sendAutoWalk(const std::vector<Direction>& path)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendAutoWalk(path);
	}
}

void Game::sendWalk(Direction dir)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendWalk(dir);
	}
}

void Game::sendTurn(Direction dir)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
		{
			switch(dir)
			{
				case DIRECTION_NORTH: game->sendTurnNorth(); break;
				case DIRECTION_EAST: game->sendTurnEast(); break;
				case DIRECTION_SOUTH: game->sendTurnSouth(); break;
				case DIRECTION_WEST: game->sendTurnWest(); break;
				default: break;
			}
		}
	}
}

void Game::sendSay(MessageMode mode, Uint16 channelId, const std::string& receiver, const std::string& message)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
		{
			// While walking with the keys it waits for a moment between two steps, at most SAY_MAX_WAIT. A key held
			// down or a program that repeats a spell doesn't make a queue of it.
			for(std::vector<PendingSay>::iterator it = m_pendingSays.begin(), end = m_pendingSays.end(); it != end; ++it)
			{
				if((*it).mode == mode && (*it).channelId == channelId && (*it).receiver == receiver && (*it).message == message)
					return;
			}
			PendingSay say;
			say.mode = mode;
			say.channelId = channelId;
			say.receiver = receiver;
			say.message = message;
			say.time = g_frameTime;
			m_pendingSays.push_back(say);
			sendPendingSays();
		}
	}
}

void Game::sendRequestChannels()
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendRequestChannels();
	}
}

void Game::sendCreatePrivateChannel()
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendCreatePrivateChannel();
	}
}

void Game::sendOpenChannel(Uint16 channelId)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendOpenChannel(channelId);
	}
}

void Game::sendCloseChannel(Uint16 channelId)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendCloseChannel(channelId);
	}
}

void Game::sendOpenPrivateChannel(const std::string& receiver)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendOpenPrivateChannel(receiver);
	}
}

void Game::sendCloseNPCChannel()
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendCloseNPCChannel();
	}
}

void Game::sendProcessRuleViolation(const std::string& reporter)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendOpenRuleViolationChannel(reporter);
	}
}

void Game::sendCloseRuleViolation(const std::string& reporter)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendCloseRuleViolationChannel(reporter);
	}
}

void Game::sendCancelRuleViolation()
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendCancelRuleViolationChannel();
	}
}

void Game::sendChannelInvite(const std::string& target, Uint16 channelId)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendChannelInvite(target, channelId);
	}
}

void Game::sendChannelExclude(const std::string& target, Uint16 channelId)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendChannelExclude(target, channelId);
	}
}

void Game::sendOpenQuestLog()
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendShowQuestLog();
	}
}

void Game::sendOpenQuestLine(Uint16 questId)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendShowQuestLine(questId);
	}
}

void Game::sendPing()
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendPing();
	}
}

void Game::sendPingBack()
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendPingBack();
	}
}

void Game::sendAttackModes()
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendAttackModes(g_engine.getAttackMode(), g_engine.getChaseMode(), g_engine.getSecureMode(), g_engine.getPvpMode());
	}
}

void Game::chaseOpponentChanged()
{
	// Called when the player picks Stand or Chase Opponent (button or hotkey)
	sendAttackModes();
	if(g_engine.getChaseMode() != CHASEMODE_FOLLOW || m_attackId == 0 || m_autoWalkDestination.x == 0xFFFF)
		return;

	// Switching Chase Opponent on with a target while a map walk is running means "go after it", so
	// the map walk ends, as it does for a new attack (see sendAttack()). On servers like TVP the
	// chase only starts from the server's attack routine, which the map walk pushed aside and a
	// stop alone doesn't bring back: asking for the same target again restarts it. Elsewhere the
	// repeated attack request changes nothing.
	stopAutoWalk();
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
		{
			if(g_clientVersion < 963)
				++m_sequence;

			game->sendAttack(m_attackId, m_sequence);
		}
	}
}

void Game::sendAttack(Creature* creature)
{
	Uint32 sequence = m_sequence;
	m_attackId = (creature ? creature->getId() : 0);
	if(g_clientVersion >= 963)
		m_sequence = (m_attackId ? m_attackId : sequence);
	else
		++m_sequence;

	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
		{
			// As in the original client, an attack ends a map walk that is still running (with Stand
			// selected too). Left running, the walk was re-sent by the walk-cancel retry after the
			// server dropped it for the attack, and that re-send switched chase off through the Auto
			// Chase Off rule in startAutoWalk(), which is meant for a new map click. Ending an attack
			// doesn't end the walk here, but a server like TVP drops it for that too.
			walkActionSent(m_attackId != 0);

			if(m_followId)
				game->sendFollow(0, sequence);

			game->sendAttack(m_attackId, m_sequence);
		}
	}
	m_followId = 0;
}

void Game::sendFollow(Creature* creature)
{
	Uint32 sequence = m_sequence;
	m_followId = (creature ? creature->getId() : 0);
	if(g_clientVersion >= 963)
		m_sequence = (m_followId ? m_followId : sequence);
	else
		++m_sequence;

	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
		{
			// Same as an attack: following ends a running map walk, as in the original client. The
			// re-sent walk used to cancel the follow straight away (startAutoWalk()).
			walkActionSent(m_followId != 0);

			if(m_attackId)
				game->sendAttack(0, sequence);

			game->sendFollow(m_followId, m_sequence);
		}
	}
	m_attackId = 0;
}

void Game::sendCancelAttackAndFollow()
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendCancelAttackAndFollow();
	}
}

void Game::sendJoinAggression(Uint32 creatureId)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendJoinAggression(creatureId);
	}
}

void Game::sendInviteToParty(Uint32 creatureId)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendInviteToParty(creatureId);
	}
}

void Game::sendJoinToParty(Uint32 creatureId)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendJoinToParty(creatureId);
	}
}

void Game::sendRevokePartyInvitation(Uint32 creatureId)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendRevokePartyInvitation(creatureId);
	}
}

void Game::sendPassPartyLeadership(Uint32 creatureId)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendPassPartyLeadership(creatureId);
	}
}

void Game::sendLeaveParty()
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendLeaveParty();
	}
}

void Game::sendEnableSharedPartyExperience(bool active)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendEnableSharedPartyExperience(active);
	}
}

void Game::sendRequestOutfit()
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendRequestOutfit();
	}
}

void Game::sendSetOutfit(Uint16 lookType, Uint8 lookHead, Uint8 lookBody, Uint8 lookLegs, Uint8 lookFeet, Uint8 lookAddons, Uint16 lookMount)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendSetOutfit(lookType, lookHead, lookBody, lookLegs, lookFeet, lookAddons, lookMount);
	}
}

void Game::sendMount(bool active)
{
	if(!hasGameFeature(GAME_FEATURE_MOUNTS))
	{
		UTIL_protocolDebugLog("game", "send mount ignored because GamePlayerMounts is disabled");
		return;
	}

	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendMount(active);
	}
}

void Game::sendEquipItem(Uint16 itemid, Uint16 count)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendEquipItem(itemid, count);
	}
}

void Game::sendMove(const Position& fromPos, Uint16 itemid, Uint8 stackpos, const Position& toPos, Uint16 count)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
		{
			if(fromPos.x != 0xFFFF)
				walkActionSent(true);
			else
				walkActionSent(false);

			game->sendMove(fromPos, itemid, stackpos, toPos, count);
		}
	}
}

void Game::sendLookAt(const Position& position, Uint16 itemId, Uint8 stackpos)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendLookAt(position, itemId, stackpos);
	}
}

void Game::sendLookInBattle(Uint32 creatureId)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendLookInBattle(creatureId);
	}
}

void Game::sendUseItem(const Position& position, Uint16 itemId, Uint8 stackpos, Uint8 index)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
		{
			if(position.x != 0xFFFF)
				walkActionSent(true);
			else
				walkActionSent(false);

			game->sendUseItem(position, itemId, stackpos, index);
		}
	}
}

void Game::sendUseItemEx(const Position& fromPos, Uint16 itemId, Uint8 fromStackPos, const Position& toPos, Uint16 toItemId, Uint8 toStackPos)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
		{
			if(fromPos.x != 0xFFFF || toPos.x != 0xFFFF)
				walkActionSent(true);
			else
				walkActionSent(false);

			game->sendUseItemEx(fromPos, itemId, fromStackPos, toPos, toItemId, toStackPos);
		}
	}
}

void Game::sendUseOnCreature(const Position& position, Uint16 itemId, Uint8 stackpos, Uint32 creatureId)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
		{
			walkActionSent(true);
			game->sendUseOnCreature(position, itemId, stackpos, creatureId);
		}
	}
}

void Game::sendRotateItem(const Position& position, Uint16 itemId, Uint8 stackpos)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
		{
			walkActionSent(false);
			game->sendRotateItem(position, itemId, stackpos);
		}
	}
}

void Game::sendWrapState(const Position& position, Uint16 itemId, Uint8 stackpos)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendWrapState(position, itemId, stackpos);
	}
}

void Game::sendCloseContainer(Uint8 containerId)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendCloseContainer(containerId);
	}
}

void Game::sendUpContainer(Uint8 containerId)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendUpContainer(containerId);
	}
}

void Game::sendUpdateContainer(Uint8 containerId)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
		{
			game->sendUpdateContainer(containerId);
			if(containerId < GAME_MAX_CONTAINERS)
				m_containerRefreshPending[containerId] = true;
		}
	}
}

void Game::sendSeekInContainer(Uint8 containerId, Uint16 index)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendSeekInContainer(containerId, index);
	}
}

void Game::sendBrowseField(const Position& position)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendBrowseField(position);
	}
}

void Game::sendOpenParentContainer(const Position& position)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendOpenParentContainer(position);
	}
}

void Game::sendTextWindow(Uint32 windowId, const std::string& text)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendTextWindow(windowId, text);
	}
}

void Game::sendHouseWindow(Uint32 windowId, Uint8 doorId, const std::string& text)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendHouseWindow(windowId, doorId, text);
	}
}

void Game::sendRequestTrade(const Position& position, Uint16 itemId, Uint8 stackpos, Uint32 creatureId)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
		{
			walkActionSent(true);
			game->sendRequestTrade(position, itemId, stackpos, creatureId);
		}
	}
}

void Game::sendLookInTrade(bool counterOffer, Uint8 index)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendLookInTrade(counterOffer, index);
	}
}

void Game::sendAcceptTrade()
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendAcceptTrade();
	}
}

void Game::sendCloseTrade()
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendCloseTrade();
	}
}

void Game::sendLookInShop(Uint16 itemid, Uint16 count)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendLookInShop(itemid, count);
	}
}

void Game::sendNPCPurchase(Uint16 itemid, Uint8 subtype, Uint16 amount)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendNPCPurchase(itemid, subtype, amount, g_engine.getIgnoreCapacity(), g_engine.getBuyWithBackpacks());
	}
}

void Game::sendNPCSell(Uint16 itemid, Uint8 subtype, Uint16 amount)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendNPCSell(itemid, subtype, amount, g_engine.getIgnoreEquiped());
	}
}

void Game::sendNPCClose()
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendNPCClose();
	}
}

void Game::sendAddVip(const std::string& name)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendAddVip(name);
	}
}

void Game::sendRemoveVip(Uint32 playerGUID)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendRemoveVip(playerGUID);
	}
}

void Game::sendEditVip(Uint32 playerGUID, const std::string& description, Uint32 iconId, bool notifyLogin, std::vector<Uint8>& groupIds)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendEditVip(playerGUID, description, iconId, notifyLogin, groupIds);
	}
}

void Game::sendVipGroupAction(VipGroupActions groupAction, Uint8 groupId, const std::string& name)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendVipGroupAction(groupAction, groupId, name);
	}
}

void Game::sendAnswerModalDialog(Uint32 dialogId, Uint8 button, Uint8 choice)
{
	if(g_engine.isIngame())
	{
		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
			game->sendAnswerModalDialog(dialogId, button, choice);
	}
}

void Game::stopActions()
{
	bool stopAttackAndFollow = (getAttackID() != 0 || getFollowID() != 0);
	stopAutoWalk();
	if(stopAttackAndFollow)
	{
		setAttackID(0);
		setFollowID(0);
		sendCancelAttackAndFollow();
	}
}

void Game::startAutoWalk(const Position& toPosition, bool clicked, bool mustReach, bool midStep)
{
	// clicked = the player clicked a destination (game window, minimap). The client's own calls,
	// which re-send or continue a walk already under way, pass false: only a real click may cancel
	// a follow or switch chase off below, or a walk re-sent after an interruption would undo a
	// command the player gave after that click.
	// mustReach = false for a minimap click: as in the original client, such a walk ends beside a
	// blocked destination instead of being refused (a re-sent walk keeps the kind of its click)
	// midStep = send the rest of a walk the server dropped for an action without waiting for the step
	// on screen to end: the server still waits for it, so the character doesn't have to stop
	Position& pos = g_map.getCentralPosition();
	m_autoWalkDestination = toPosition;
	m_limitWalkDestination.x = 0xFFFF;
	m_routeStopsBeside = false;
	if(clicked)
	{
		m_autoWalkClicked = true;
		m_actionCancelUntil = 0;
		m_autoWalkMustReach = mustReach;
	}

	// A map/screen click to walk cancels an active follow, matching the real client (same reasoning
	// as the keyboard path in checkMovement()).
	if(clicked && getFollowID() != 0)
	{
		setFollowID(0);
		sendCancelAttackAndFollow();
	}

	// A walk dropped for an action carries on only once the server has done it: Game::update starts
	// it then, towards the destination clicked last
	Creature* player = g_map.getLocalCreature();
	if(!player || (!midStep && (player->isPreWalking() || player->isWalking())) || m_walkRetryAfterAction)
		return;

	// The same for a walk that starts right after an action, which it would wipe
	if(m_actionSentTime != 0 && (g_frameTime - m_actionSentTime) < ACTION_SETTLE_TIME)
	{
		m_walkRetryTime = m_actionSentTime + ACTION_SETTLE_TIME;
		m_walkRetryAfterAction = true;
		return;
	}

	// A step on screen the server hasn't taken yet was dropped with the walk: the new route starts with it
	Direction firstStep = ((midStep && player->isPreWalking()) ? player->getWalkDirection() : DIRECTION_INVALID);
	Position startPos = (firstStep != DIRECTION_INVALID ? pos.translatedToDirection(firstStep) : pos);

	// A click made in the middle of a step starts its walk from here when that step ends
	bool clickedWalk = m_autoWalkClicked;
	m_autoWalkClicked = false;

	if(player->getSpeed() == 0)
	{
		g_game.processTextMessage(MessageFailure, "Sorry, not possible.");
		m_autoWalkDestination.x = 0xFFFF;
		return;
	}

	// The original refuses a minimap click, like a game window click, on a square in view that can't
	// be walked on: a wall, water, or a creature standing there (it counts creatures as unpassable
	// objects). Only squares out of view are left to the route, which ends beside one recorded as
	// blocked on the automap (a creature last seen there, for example). Checked once, for the click.
	if(clickedWalk && !m_autoWalkMustReach && toPosition.z == pos.z && toPosition != pos)
	{
		Tile* endTile = g_map.getTile(toPosition);
		if(endTile && endTile->hasGround() && !endTile->isWalkable())
		{
			g_game.processTextMessage(MessageFailure, "Sorry, not possible.");
			m_autoWalkDestination.x = 0xFFFF;
			m_autoWalkDirections.clear();
			return;
		}
	}

	bool stopsBeside = false;
	PathFind result = PathFind_ReturnSuccessfull;
	if(firstStep != DIRECTION_INVALID && startPos == toPosition)
		m_autoWalkDirections.clear(); // only that step is left
	else
		result = g_map.findPath(m_autoWalkDirections, startPos, toPosition, m_autoWalkMustReach, &stopsBeside);
	if(result != PathFind_ReturnSuccessfull)
	{
		switch(result)
		{
			case PathFind_ReturnImpossible: g_game.processTextMessage(MessageFailure, "Sorry, not possible."); break;
			case PathFind_ReturnTooFar: g_game.processTextMessage(MessageFailure, "Destination is out of range."); break;
			case PathFind_ReturnFirstGoDownStairs: g_game.processTextMessage(MessageFailure, "First go downstairs."); break;
			case PathFind_ReturnFirstGoUpStairs: g_game.processTextMessage(MessageFailure, "First go upstairs."); break;
			case PathFind_ReturnNoWay: g_game.processTextMessage(MessageFailure, "There is no way."); break;
			default: break;
		}
		m_autoWalkDestination.x = 0xFFFF;
		if(firstStep != DIRECTION_INVALID)
			sendWalk(firstStep); // nothing further, but the step on screen is still to be taken
		return;
	}

	// Classic 7.4 height rule, click/auto-walk case. Intermediate levitation tiles are already
	// routed around (they're non-pathable), but the *clicked destination* tile only has to pass
	// isWalkable() -- isPathable() is skipped for the endpoint -- so clicking directly on a tile
	// whose stacked elevation items raise it more than one level above the tile we'd step off
	// still routes us onto it. The gameserver then refuses that final step, which shows as the
	// character walking up and getting bumped back. The real client instead stops one square
	// short with "Sorry, not possible." Reproduce that by dropping the height-blocked final step
	// so it's never sent, letting the walk end on the adjacent tile; the message is deferred
	// until we actually arrive there (see checkLocalCreatureMovement()).
	m_heightBlockStopPos.x = 0xFFFF;
	if(m_autoWalkDirections.size() >= 2)
	{
		Position stepPos = startPos;
		for(size_t i = m_autoWalkDirections.size() - 1; i >= 1; --i)
			stepPos = stepPos.translatedToDirection(m_autoWalkDirections[i]);

		Position finalPos = stepPos.translatedToDirection(m_autoWalkDirections[0]);
		Tile* fromTile = g_map.getTile(stepPos);
		Tile* toTile = g_map.getTile(finalPos);
		if(fromTile && toTile && (fromTile->getHeightCount() - toTile->getHeightCount() < -1))
		{
			m_autoWalkDirections.erase(m_autoWalkDirections.begin()); //drop the height-blocked final step
			m_autoWalkDestination.x = 0xFFFF; //don't keep re-pathing onto the blocked tile
			m_heightBlockStopPos = stepPos; //message fires when we reach this tile
		}
	}

	if(clickedWalk && getAttackID() != 0 && g_engine.getChaseMode() == CHASEMODE_FOLLOW && g_engine.hasAutoChaseOff())
	{
		g_engine.setChaseMode(CHASEMODE_STAND);
		sendAttackModes();
	}

	if(m_autoWalkDirections.size() == 1 && !player->isWalking())
	{
		m_autoWalkDestination.x = 0xFFFF;
		m_playerCurrentDir = m_autoWalkDirections.back();
		m_playerMovement = m_playerCurrentDir;
		m_autoWalkDirections.clear();
		checkLocalCreatureMovement();
		return;
	}

	m_limitWalkDestination = startPos.translatedToDirections(m_autoWalkDirections);
	if((m_autoWalkDirections.empty() && firstStep == DIRECTION_INVALID) || m_limitWalkDestination == pos)
	{
		// A route that ends where we stand would re-path forever (checkLocalCreatureMovement() sees
		// the limit reached and calls straight back into here)
		g_game.processTextMessage(MessageFailure, "There is no way.");
		m_autoWalkDestination.x = 0xFFFF;
		m_limitWalkDestination.x = 0xFFFF;
		m_autoWalkDirections.clear();
		return;
	}

	m_routeStopsBeside = stopsBeside;
	if(firstStep != DIRECTION_INVALID)
	{
		// The step on screen is the route's first one, but it isn't ours to take any more
		m_autoWalkDirections.push_back(firstStep);
		sendAutoWalk(m_autoWalkDirections);
		m_autoWalkDirections.pop_back();
	}
	else
		sendAutoWalk(m_autoWalkDirections);
	if(m_startingAutoWalk)
		return; //never recurse: the outer call already runs checkLocalCreatureMovement()

	m_startingAutoWalk = true;
	checkLocalCreatureMovement();
	m_startingAutoWalk = false;
}

void Game::stopAutoWalk()
{
	// Not only with a destination: a route that stops in front of a square too high to step up on has
	// none, and the arrow keys did nothing until it had been walked to its end
	if(!isAutoWalking())
		return;

	Position& pos = g_map.getCentralPosition();
	if(pos != m_autoWalkDestination)
	{
		m_autoWalkDestination.x = 0xFFFF;
		m_limitWalkDestination.x = 0xFFFF;
		m_autoWalkDirections.clear();
		m_walkRetryTime = 0; //manual override also cancels any pending walk-cancel retry
		m_walkRetryAfterAction = false;
		m_actionCancelUntil = 0;
		m_heightBlockStopPos.x = 0xFFFF; //manual override cancels any pending height-block message
		m_autoWalkClicked = false;
		//The server may still answer with a cancel for the steps it holds: see processWalkCancel()
		m_stopWalkPending = true;
		m_takeoverWalkStartTime = 0;
		sendWalk(DIRECTION_INVALID);
	}
}

bool Game::isAutoWalking()
{
	return (m_autoWalkDestination.x != 0xFFFF || m_limitWalkDestination.x != 0xFFFF || !m_autoWalkDirections.empty());
}

void Game::walkActionSent(bool endsMapWalk)
{
	// Called right before an action the server queues is sent (an attack, a follow, a use, a move, a
	// spell or chat, turning an item, a trade request). If the player is walking, a server like TVP
	// drops that walk for it and answers with a cancel (processWalkCancel). That also goes for a step
	// taken with the movement keys.
	m_actionCancelUntil = g_frameTime + ACTION_WALK_CANCEL_WINDOW;
	m_actionSentTime = g_frameTime;
	m_actionEndsWalk = endsMapWalk;

	// The original client drops its map walk before it sends an attack, a follow, a use, use-with or
	// move of something on the map, a use on a creature, or a trade request. Nothing is sent: a server
	// like TVP drops the walk itself, and when the target is out of reach it walks there on its own.
	if(endsMapWalk)
	{
		// A step on screen still waiting to be sent again after an earlier action: one taken with the
		// movement keys is sent once this action is done, one of a map walk ends with that walk
		Creature* player = g_map.getLocalCreature();
		bool stepDropped = (m_walkRetryAfterAction && player && player->isPreWalking());
		if(stepDropped && !isAutoWalking())
		{
			m_walkRetryTime = g_frameTime + ACTION_SETTLE_TIME;
			return;
		}

		m_autoWalkDestination.x = 0xFFFF;
		m_limitWalkDestination.x = 0xFFFF;
		m_autoWalkDirections.clear();
		m_walkRetryTime = 0;
		m_walkRetryAfterAction = false;
		m_heightBlockStopPos.x = 0xFFFF;
		m_autoWalkClicked = false;
		if(stepDropped)
			player->stopMove();
		return;
	}

	// Anything else keeps the walk. One already waiting to be re-sent now has to wait for this action too.
	if(m_walkRetryTime != 0)
	{
		m_walkRetryAfterAction = true;
		m_walkRetryTime = g_frameTime + ACTION_SETTLE_TIME;
	}
}

bool Game::isGoodMomentToSay()
{
	// The server drops what is queued when something new arrives: a spell that reaches it right after a
	// step wipes the step, and a step right after a spell wipes the spell. In between there is time for both.
	if(m_lastSayTime != 0 && (g_frameTime - m_lastSayTime) < ACTION_SETTLE_TIME)
		return false;

	Creature* player = g_map.getLocalCreature();
	if(!player)
		return true;

	if(isAutoWalking())
		return true; // a map walk: sent at once, as in the original client. The server has the whole route, so no step of ours can meet the spell there

	if(player->isPreWalking() || m_walkRetryAfterAction)
		return false; // the server hasn't taken the step on screen yet, or waits for the rest of the walk

	if(player->isWalking() && (isAutoWalking() || m_playerMovement != DIRECTION_INVALID || m_playerCurrentDir != DIRECTION_INVALID))
		return (SDL_static_cast(Sint32, player->getWalkEndTime() - g_frameTime) >= SDL_static_cast(Sint32, ACTION_SETTLE_TIME));

	return true;
}

void Game::sendPendingSays()
{
	while(!m_pendingSays.empty() && (isGoodMomentToSay() || (g_frameTime - m_pendingSays.front().time) >= SAY_MAX_WAIT))
	{
		PendingSay say = m_pendingSays.front();
		m_pendingSays.erase(m_pendingSays.begin());
		if(!g_engine.isIngame())
			continue;

		ProtocolGame* game = GET_SAFE_PROTOCOLGAME;
		if(game && game->canPerformAction())
		{
			walkActionSent(false);
			m_lastSayTime = g_frameTime;
			game->sendSay(say.mode, say.channelId, say.receiver, say.message);
		}
	}
}

void Game::update()
{
	sendPendingSays();
	g_chat.checkRejoins();

	if(m_walkRetryAfterAction)
	{
		// A walk dropped for an action (processWalkCancel) is sent again once the server has done the
		// action, also while a step is still on screen: the server starts the next step only when that
		// one has ended, so a walk that arrives in time isn't interrupted at all
		if(m_walkRetryTime == 0 || SDL_static_cast(Sint32, g_frameTime - m_walkRetryTime) >= 0)
		{
			Creature* player = g_map.getLocalCreature();
			m_walkRetryTime = 0;
			m_walkRetryAfterAction = false;
			if(player && player->isPreWalking())
				m_resentWalkStartTime = player->getWalkStartTime();

			if(m_autoWalkDestination.x != 0xFFFF)
				startAutoWalk(m_autoWalkDestination, false, m_autoWalkMustReach, true);
			else if(player && player->isPreWalking())
				sendWalk(player->getWalkDirection());
		}
	}
	else if(m_walkRetryTime != 0 && g_frameTime >= m_walkRetryTime)
	{
		Creature* player = g_map.getLocalCreature();
		if(player && (player->isPreWalking() || player->isWalking()))
		{
			m_walkRetryTime = g_frameTime + 50;
			return;
		}

		m_walkRetryTime = 0;
		if(m_autoWalkDestination.x != 0xFFFF)
			startAutoWalk(m_autoWalkDestination, false);
	}

	// Deferred "Sorry, not possible." for a height-blocked click target (see startAutoWalk):
	// fires once we've actually arrived on the tile in front of it, like the real client.
	if(m_heightBlockStopPos.x != 0xFFFF)
	{
		Creature* player = g_map.getLocalCreature();
		if(player && !player->isWalking() && !player->isPreWalking() && g_map.getCentralPosition() == m_heightBlockStopPos)
		{
			g_game.processTextMessage(MessageFailure, "Sorry, not possible.");
			m_heightBlockStopPos.x = 0xFFFF;
		}
	}
}

void Game::checkServerMovement(Direction dir)
{
	if(!m_autoWalkDirections.empty())
	{
		Direction walkDir = m_autoWalkDirections.back();
		if(walkDir != dir)
		{
			//Stop autowalk because we got server interrupt our walking
			m_autoWalkDestination.x = 0xFFFF;
			m_limitWalkDestination.x = 0xFFFF;
			m_autoWalkDirections.clear();
		}
		else
			m_autoWalkDirections.pop_back();
	}
}

void Game::beginServerUpdate()
{
	m_serverUpdate = true;
}

void Game::endServerUpdate()
{
	m_serverUpdate = false;
	if(m_movementDeferred)
	{
		m_movementDeferred = false;
		checkLocalCreatureMovement();
	}
}

void Game::checkLocalCreatureMovement()
{
	// While a server packet is being parsed the map can be half rebuilt (a floor change can arrive
	// as a full map description, which deletes every tile and re-adds them one by one): predicting
	// a step from that state uses tiles that don't exist yet. Run the check once the whole packet
	// is applied, still in the same frame (Protocol::onRecv calls endServerUpdate()).
	if(m_serverUpdate)
	{
		m_movementDeferred = true;
		return;
	}

	// See processWalkCancel(): while a walk-cancel retry is on cooldown, don't opportunistically
	// start a new step here -- Game::update() fires the real, resynced retry once the cooldown
	// elapses.
	if(m_walkRetryTime != 0)
		return;

	Creature* player = g_map.getLocalCreature();
	if(!player || player->isPreWalking() || player->isWalking() || player->getSpeed() == 0)
		return;

	Position& pos = player->getCurrentPosition();
	if((m_limitWalkDestination.x == 0xFFFF && m_autoWalkDestination.x != 0xFFFF) || (m_limitWalkDestination.x != 0xFFFF && pos == m_limitWalkDestination))
	{
		// Arrived, or beside a blocked destination at the end of a route that stops there (the
		// original drops the destination with that route; a new search would step into the square)
		if(pos == m_autoWalkDestination || (m_routeStopsBeside && pos == m_limitWalkDestination))
		{
			m_autoWalkDestination.x = 0xFFFF;
			m_limitWalkDestination.x = 0xFFFF;
			m_autoWalkDirections.clear();
		}
		else
			startAutoWalk(m_autoWalkDestination, false);
		return;
	}

	Position topos;
	bool prewalk = false;
	bool sendwalk = false;
	Direction walkDir = DIRECTION_INVALID;
	if(!m_autoWalkDirections.empty())
	{
		// As in the original 7.72 client, the next step of a route is shown straight away only onto a
		// square that can be seen to be free: ground to stand on, nothing that can't be walked on (an
		// item or a creature) and not too high to step up. Otherwise the step is left to the server,
		// which has the whole route: when it makes the step, checkServerMovement() takes it off the
		// route; when it can't, its cancel plans the walk again (processWalkCancel). So a creature that
		// walks into the route no longer gets a slide into its square and back.
		walkDir = m_autoWalkDirections.back();
		topos = pos.translatedToDirection(walkDir);
		Tile* toTile = g_map.getTile(topos);
		Tile* fromTile = g_map.getTile(pos);
		bool heightBlocked = fromTile && toTile && (fromTile->getHeightCount() - toTile->getHeightCount() < -1);
		if(!toTile || !toTile->isWalkable() || heightBlocked)
			return;

		m_autoWalkDirections.pop_back();
		prewalk = true;
	}
	else if(m_playerCurrentDir != DIRECTION_INVALID)
	{
		if(m_playerCurrentDir != m_playerLastDir)
		{
			walkDir = SDL_static_cast(Direction, m_playerCurrentDir);
			m_playerMovement = DIRECTION_INVALID;
		}
		else
		{
			switch(m_playerCurrentDir)
			{
				case DIRECTION_NORTH:
				{
					if(m_playerMovement == DIRECTION_NORTH)
					{
						walkDir = DIRECTION_NORTH;
						m_playerMovement = DIRECTION_INVALID;
					}
				}
				break;
				case DIRECTION_EAST:
				{
					if(m_playerMovement == DIRECTION_EAST)
					{
						walkDir = DIRECTION_EAST;
						m_playerMovement = DIRECTION_INVALID;
					}
				}
				break;
				case DIRECTION_SOUTH:
				{
					if(m_playerMovement == DIRECTION_SOUTH)
					{
						walkDir = DIRECTION_SOUTH;
						m_playerMovement = DIRECTION_INVALID;
					}
				}
				break;
				case DIRECTION_WEST:
				{
					if(m_playerMovement == DIRECTION_WEST)
					{
						walkDir = DIRECTION_WEST;
						m_playerMovement = DIRECTION_INVALID;
					}
				}
				break;
				case DIRECTION_SOUTHWEST:
				{
					if(m_playerMovement == DIRECTION_SOUTHWEST)
					{
						walkDir = DIRECTION_SOUTHWEST;
						m_playerMovement = DIRECTION_INVALID;
					}
				}
				break;
				case DIRECTION_SOUTHEAST:
				{
					if(m_playerMovement == DIRECTION_SOUTHEAST)
					{
						walkDir = DIRECTION_SOUTHEAST;
						m_playerMovement = DIRECTION_INVALID;
					}
				}
				break;
				case DIRECTION_NORTHWEST:
				{
					if(m_playerMovement == DIRECTION_NORTHWEST)
					{
						walkDir = DIRECTION_NORTHWEST;
						m_playerMovement = DIRECTION_INVALID;
					}
				}
				break;
				case DIRECTION_NORTHEAST:
				{
					if(m_playerMovement == DIRECTION_NORTHEAST)
					{
						walkDir = DIRECTION_NORTHEAST;
						m_playerMovement = DIRECTION_INVALID;
					}
				}
				break;
				default: break;
			}
		}

		if(walkDir != DIRECTION_INVALID)
		{
			topos = pos.translatedToDirection(walkDir);
			m_playerCurrentDir = DIRECTION_INVALID;

			Tile* toTile = g_map.getTile(topos);
			Tile* fromTile = g_map.getTile(pos);
			// Classic 7.4: stacking more than one levitation-causing item makes a tile
			// unwalkable from an ordinary (lower) same-floor tile -- mirrors the gameserver's
			// Tile::queryAdd rule (fromTile.getHeight() - toTile.getHeight() < -1 => blocked),
			// so the client doesn't animate a walk attempt the server always rejects. Later
			// Tibia versions removed this cap entirely, but this build is locked to classic behavior.
			bool heightBlocked = fromTile && toTile && (fromTile->getHeightCount() - toTile->getHeightCount() < -1);
			if(toTile && toTile->isWalkable() && !heightBlocked)
			{
				prewalk = true;
				sendwalk = true;
			}
			else
			{
				//Check if we can go up
				Tile* tile = g_map.getTile(pos);
				if(tile && tile->calculateElevation() >= ITEM_MAX_ELEVATION)
				{
					Position uppos = topos;
					if(uppos.up())
					{
						toTile = g_map.getTile(uppos);
						if(toTile && toTile->isWalkable())
						{
							//Check what server thinks about our movement :)
							sendwalk = true;
						}
					}
				}

				if(!sendwalk)
				{
					//Check if we can go down
					Position downpos = topos;
					if(downpos.down())
					{
						toTile = g_map.getTile(downpos);
						if(toTile && toTile->isWalkable() && toTile->calculateElevation() >= ITEM_MAX_ELEVATION)
						{
							//Check what server thinks about our movement :)
							sendwalk = true;
						}
					}
				}

				if(!sendwalk)
					g_game.processTextMessage(MessageFailure, "Sorry, not possible.");
			}
		}
	}

	if(walkDir != DIRECTION_INVALID)
	{
		m_playerLastDir = SDL_static_cast(Uint8, walkDir);
		m_takeoverWalkStartTime = 0;
		if(prewalk)
			player->preMove(pos, topos);
		if(sendwalk)
		{
			// The first key step after a stopped map walk whose cancel hasn't come yet: the server
			// will answer this request with that cancel (see processWalkCancel())
			if(m_stopWalkPending && prewalk && player->isPreWalking())
			{
				m_stopWalkPending = false;
				m_takeoverWalkStartTime = player->getWalkStartTime();
			}
			sendWalk(walkDir);
		}
	}
}

void Game::checkMovement(Direction dir)
{
	stopAutoWalk();

	// Manual keyboard (arrow/WASD) movement cancels an active follow, matching the real client --
	// taking manual walking control drops you out of follow. (Attack is untouched: follow and
	// attack are mutually exclusive, so getFollowID() is only set when you're purely following.)
	if(getFollowID() != 0)
	{
		setFollowID(0);
		sendCancelAttackAndFollow();
	}

	if(getAttackID() != 0 && g_engine.getChaseMode() == CHASEMODE_FOLLOW && g_engine.hasAutoChaseOff())
	{
		g_engine.setChaseMode(CHASEMODE_STAND);
		sendAttackModes();
	}

	m_playerCurrentDir = dir;
	m_playerMovement = dir;
	checkLocalCreatureMovement();
}

void Game::releaseMovement()
{
	m_playerMovement = DIRECTION_INVALID;
}

void Game::switchToNextChannel()
{
	g_chat.switchToNextChannel();
}

void Game::switchToPreviousChannel()
{
	g_chat.switchToPreviousChannel();
}

void Game::closeCurrentChannel()
{
	Channel* channel = g_chat.getCurrentChannel();
	if(channel && channel->channelClosable)
		g_chat.leaveChannel(channel->channelId);
}

void Game::openHelpChannel()
{
	sendOpenChannel(SDL_static_cast(Uint16, g_chat.getHelpChannelId()));
}

void Game::openNPCChannel()
{
	if(g_game.hasGameFeature(GAME_FEATURE_NPC_INTERFACE))
	{
		g_chat.openChannel(CHANNEL_ID_NPC, CHANNEL_NAME_NPC);
		g_chat.setCurrentChannel(CHANNEL_ID_NPC);
	}
}

void Game::switchToDefault()
{
	g_chat.setCurrentChannel(CHANNEL_ID_DEFAULT);
}

void Game::minimapCenter()
{
	g_automap.setPosition(g_automap.getCentralPosition());
}

void Game::minimapFloorDown()
{
	Position& pos = g_automap.getPosition();
	g_automap.setPosition(Position(pos.x, pos.y, pos.z + 1));
}

void Game::minimapFloorUp()
{
	Position& pos = g_automap.getPosition();
	g_automap.setPosition(Position(pos.x, pos.y, pos.z - 1));
}

// One compass click or Alt+arrow scrolls 12 pixels at every zoom, as in the real 7.72 client:
// 24 / zoom squares (24, 12, 6 or 3)
Sint32 Game::minimapScrollStep()
{
	return 24 / g_automap.getZoom();
}

void Game::minimapScrollEast()
{
	Position& pos = g_automap.getPosition();
	g_automap.setPosition(Position(SDL_static_cast(Uint16, pos.x + minimapScrollStep()), pos.y, pos.z));
}

void Game::minimapScrollNorth()
{
	Position& pos = g_automap.getPosition();
	g_automap.setPosition(Position(pos.x, SDL_static_cast(Uint16, pos.y - minimapScrollStep()), pos.z));
}

void Game::minimapScrollSouth()
{
	Position& pos = g_automap.getPosition();
	g_automap.setPosition(Position(pos.x, SDL_static_cast(Uint16, pos.y + minimapScrollStep()), pos.z));
}

void Game::minimapScrollWest()
{
	Position& pos = g_automap.getPosition();
	g_automap.setPosition(Position(SDL_static_cast(Uint16, pos.x - minimapScrollStep()), pos.y, pos.z));
}

void Game::minimapZoomIn()
{
	g_automap.zoomIn();
}

void Game::minimapZoomOut()
{
	g_automap.zoomOut();
}

void Game::minimapSetZoom(Sint32 zoom)
{
	g_automap.setZoom(zoom);
}

Sint32 Game::minimapGetZoom()
{
	return g_automap.getZoom();
}

Uint8 Game::findEmptyContainerId()
{
	for(Uint8 i = 0; i < GAME_MAX_CONTAINERS; ++i)
	{
		if(!m_containers[i])
			return i;
	}
	return 0x0F;
}

bool Game::containerHasParent(Uint8 cid)
{
	Container* container = findContainer(cid);
	if(container && container->hasParent())
		return true;

	return false;
}

static const Uint32 EXP_SPEED_WINDOW = 3600; //seconds

void Game::resetPlayerExperienceTable()
{
	m_expTable.clear();
	m_playerExpSpeed = 0.0;
}

void Game::updatePlayerExperienceTable()
{
	// The experience gained in the last hour (or since the login or the last reset), divided by that
	// time. It used to be the last five minutes, so the number jumped with every good or slow spell.
	// Only gains are added up: experience lost by dying made the difference wrap to a huge number.
	Uint32 timeStamp = g_frameTime / 1000;
	if(m_expTable.empty())
		m_expGained = 0;
	else if(m_playerExperience > m_expLast)
		m_expGained += m_playerExperience - m_expLast;
	m_expLast = m_playerExperience;

	m_expTable.push_back(std::make_pair(timeStamp, m_expGained));
	while(m_expTable.size() > 1 && timeStamp - m_expTable.front().first > EXP_SPEED_WINDOW)
		m_expTable.pop_front();

	// The first minute counts as a whole one, or a kill right after the start would show a wild number
	std::pair<Uint32, Uint64>& pair = m_expTable.front();
	double timeDiff = SDL_static_cast(double, (timeStamp - pair.first));
	m_playerExpSpeed = SDL_static_cast(double, (m_expGained - pair.second)) / UTIL_max<double>(timeDiff, 60.0);
}

std::string Game::getPlayerName()
{
	Creature* player = g_map.getLocalCreature();
	if(player)
		return player->getName();

	return std::string();
}

void Game::setPlayerExperience(Uint64 experience)
{
	if(m_playerExperience != experience)
	{
		m_playerExperience = experience;
		m_cached_stats |= CACHED_STAT_EXPERIENCE;
	}
}

void Game::setPlayerCapacity(double capacity, double totalCapacity)
{
	if(m_playerCapacity != capacity || m_playerTotalCapacity != totalCapacity)
	{
		m_playerCapacity = capacity;
		m_playerTotalCapacity = totalCapacity;
		m_cached_stats |= CACHED_STAT_CAPACITY;
	}
}

void Game::setPlayerHealth(Uint32 health, Uint32 maxHealth)
{
	if(m_playerHealth != health || m_playerMaxHealth != maxHealth)
	{
		m_playerHealth = health;
		m_playerMaxHealth = maxHealth;
		if(maxHealth == 0)
			m_playerHealthPercent = 100;
		else
			m_playerHealthPercent = SDL_static_cast(Uint8, SDL_static_cast(Uint64, health) * SDL_static_cast(Uint64, 100) / SDL_static_cast(Uint64, maxHealth));

		m_cached_stats |= CACHED_STAT_HEALTH;
	}
}

void Game::setPlayerMana(Uint32 mana, Uint32 maxMana)
{
	if(m_playerMana != mana || m_playerMaxMana != maxMana)
	{
		m_playerMana = mana;
		m_playerMaxMana = maxMana;
		if(maxMana == 0)
			m_playerManaPercent = 100;
		else
			m_playerManaPercent = SDL_static_cast(Uint8, SDL_static_cast(Uint64, mana) * SDL_static_cast(Uint64, 100) / SDL_static_cast(Uint64, maxMana));

		m_cached_stats |= CACHED_STAT_MANA;
	}
}

void Game::setPlayerLevel(Uint16 level, Uint8 levelPercent)
{
	if(m_playerLevel != level || m_playerLevelPercent != levelPercent)
	{
		m_playerLevel = level;
		m_playerLevelPercent = levelPercent;
		m_cached_stats |= CACHED_STAT_LEVEL;
	}
}

void Game::setPlayerMagicLevel(Uint16 level, Uint16 baseLevel, Uint8 levelPercent)
{
	if(m_playerMagicLevel != level || m_playerBaseMagicLevel != baseLevel || m_playerMagicLevelPercent != levelPercent)
	{
		m_playerMagicLevel = level;
		m_playerBaseMagicLevel = baseLevel;
		m_playerMagicLevelPercent = levelPercent;
		m_cached_stats |= CACHED_STAT_MAGICLEVEL;
	}
}

void Game::setPlayerStamina(Uint16 stamina)
{
	if(m_playerStamina != stamina)
	{
		m_playerStamina = stamina;
		m_cached_stats |= CACHED_STAT_STAMINA;
	}
}

void Game::setPlayerSoul(Uint8 soul)
{
	if(m_playerSoul != soul)
	{
		m_playerSoul = soul;
		m_cached_stats |= CACHED_STAT_SOUL;
	}
}

void Game::setPlayerBaseSpeed(Uint16 baseSpeed)
{
	if(m_playerBaseSpeed != baseSpeed)
	{
		m_playerBaseSpeed = baseSpeed;
		m_cached_stats |= CACHED_STAT_SPEED;
	}
}

void Game::setPlayerRegeneration(Uint16 regeneration)
{
	if(m_playerRegeneration != regeneration)
	{
		m_playerRegeneration = regeneration;
		m_cached_stats |= CACHED_STAT_REGENERATION;
	}
}

void Game::setPlayerOfflineTraining(Uint16 offlineTime)
{
	if(m_playerOfflineTraining != offlineTime)
	{
		m_playerOfflineTraining = offlineTime;
		m_cached_stats |= CACHED_STAT_TRAINING;
	}
}

void Game::setPlayerExpBonus(double expBonus)
{
	if(m_playerExpBonus != expBonus)
	{
		m_playerExpBonus = expBonus;
		m_cached_stats |= CACHED_STAT_XPGAIN;
	}
}

void Game::setPlayerExpBonus(Uint16 baseXp, Uint16 voucherXp, Uint16 grindingXp, Uint16 storeXp, Uint16 huntingXp)
{
	if(m_playerBaseXpGain != baseXp || m_playerVoucherXpGain != voucherXp || m_playerGrindingXpGain != grindingXp || m_playerStoreXpGain != storeXp || m_playerHuntingXpGain != huntingXp)
	{
		m_playerBaseXpGain = baseXp;
		m_playerVoucherXpGain = voucherXp;
		m_playerGrindingXpGain = grindingXp;
		m_playerStoreXpGain = storeXp;
		m_playerHuntingXpGain = huntingXp;
		m_cached_stats |= CACHED_STAT_XPGAIN;
	}
}

void Game::setPlayerSkill(Skills skill, Uint16 level, Uint16 baseLevel, Uint8 levelPercent)
{
	if(m_playerSkillsLevel[skill] != level || m_playerSkillsBaseLevel[skill] != baseLevel || m_playerSkillsLevelPercent[skill] != levelPercent)
	{
		m_playerSkillsLevel[skill] = level;
		m_playerSkillsBaseLevel[skill] = baseLevel;
		m_playerSkillsLevelPercent[skill] = levelPercent;
		switch(skill)
		{
			case Skills_Fist: m_cached_skills |= CACHED_SKILL_FIST;
			case Skills_Club: m_cached_skills |= CACHED_SKILL_CLUB;
			case Skills_Sword: m_cached_skills |= CACHED_SKILL_SWORD;
			case Skills_Axe: m_cached_skills |= CACHED_SKILL_AXE;
			case Skills_Distance: m_cached_skills |= CACHED_SKILL_DISTANCE;
			case Skills_Shielding: m_cached_skills |= CACHED_SKILL_SHIELDING;
			case Skills_Fishing: m_cached_skills |= CACHED_SKILL_FISHING;
			case Skills_CriticalChance: m_cached_skills |= CACHED_SKILL_CRITICAL;
			case Skills_CriticalDamage: m_cached_skills |= CACHED_SKILL_CRITICAL;
			case Skills_LifeLeechChance: m_cached_skills |= CACHED_SKILL_LIFELEECH;
			case Skills_LifeLeechAmount: m_cached_skills |= CACHED_SKILL_LIFELEECH;
			case Skills_ManaLeechChance: m_cached_skills |= CACHED_SKILL_MANALEECH;
			case Skills_ManaLeechAmount: m_cached_skills |= CACHED_SKILL_MANALEECH;
			default: break;
		}
	}
}
