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

#include "GUI_UTIL.h"
#include "../engine.h"
#include "../GUI_Elements/GUI_Window.h"
#include "../GUI_Elements/GUI_Button.h"
#include "../GUI_Elements/GUI_Separator.h"
#include "../GUI_Elements/GUI_CheckBox.h"
#include "../GUI_Elements/GUI_ListBox.h"
#include "../GUI_Elements/GUI_Label.h"
#include "../GUI_Elements/GUI_TextBox.h"
#include "../GUI_Elements/GUI_Grouper.h"
#include "itemUI.h"

//The player's own hotkeys: any key, alone or with Shift, Ctrl or Alt, says a text, puts it in the chat
//line or uses an object. Every row has its own key; New adds a row, Change key gives the selected row
//another key. Below them, apart from the list, the key that starts and stops the CAM recorder.
#define HOTKEYS_TITLE "Hotkey Options"
#define HOTKEYS_WIDTH 285
#if CLIENT_OBJECT_HOTKEYS > 0
#define HOTKEYS_OBJECT_SECTION_H 92
#else
#define HOTKEYS_OBJECT_SECTION_H 0
#endif
#define HOTKEYS_HEIGHT (384 + HOTKEYS_OBJECT_SECTION_H)
#define HOTKEYS_CANCEL_EVENTID 1000
#define HOTKEYS_OK_EVENTID 1001

//"Hotkeys:" label
#define HOTKEYS_LABEL_LIST_X 18
#define HOTKEYS_LABEL_LIST_Y 18
#define HOTKEYS_LABEL_LIST_TITLE "Hotkeys:"

//Hotkey list
#define HOTKEYS_LIST_X 18
#define HOTKEYS_LIST_Y 30
#define HOTKEYS_LIST_W (HOTKEYS_WIDTH - 36)
#define HOTKEYS_LIST_H 130
#define HOTKEYS_LIST_EVENTID 1002

//New / Remove / Change key buttons
#define HOTKEYS_KEYBUTTONS_Y 166
#define HOTKEYS_NEW_BUTTON_TEXT "New"
#define HOTKEYS_NEW_BUTTON_X 18
#define HOTKEYS_NEW_BUTTON_W GUI_UI_BUTTON_43PX_GRAY_UP_W
#define HOTKEYS_NEW_BUTTON_EVENTID 1007
#define HOTKEYS_REMOVE_BUTTON_TEXT "Remove"
#define HOTKEYS_REMOVE_BUTTON_X (HOTKEYS_NEW_BUTTON_X + HOTKEYS_NEW_BUTTON_W + 4)
#define HOTKEYS_REMOVE_BUTTON_W GUI_UI_BUTTON_43PX_GRAY_UP_W
#define HOTKEYS_REMOVE_BUTTON_EVENTID 1008
#define HOTKEYS_CHANGE_BUTTON_TEXT "Change key"
#define HOTKEYS_CHANGE_BUTTON_X (HOTKEYS_REMOVE_BUTTON_X + HOTKEYS_REMOVE_BUTTON_W + 4)
#define HOTKEYS_CHANGE_BUTTON_W GUI_UI_BUTTON_86PX_GRAY_UP_W
#define HOTKEYS_CHANGE_BUTTON_EVENTID 1009

//Info line: what the key replaces, or what to do next
#define HOTKEYS_INFO_X 18
#define HOTKEYS_INFO_Y 192
#define HOTKEYS_INFO_EVENTID 1010

//"Edit hotkey text:" label
#define HOTKEYS_LABEL_TEXT_X 18
#define HOTKEYS_LABEL_TEXT_Y 210
#define HOTKEYS_LABEL_TEXT_TITLE "Edit hotkey text:"

//Text input box
#define HOTKEYS_TEXTBOX_X 18
#define HOTKEYS_TEXTBOX_Y 224
#define HOTKEYS_TEXTBOX_W (HOTKEYS_WIDTH - 36)
#define HOTKEYS_TEXTBOX_H 16
#define HOTKEYS_TEXTBOX_EVENTID 1003

//"Send automatically" checkbox
#define HOTKEYS_SEND_AUTO_TEXT "Send automatically"
#define HOTKEYS_SEND_AUTO_X 18
#define HOTKEYS_SEND_AUTO_Y 246
#define HOTKEYS_SEND_AUTO_W (HOTKEYS_WIDTH - 36)
#define HOTKEYS_SEND_AUTO_H 22
#define HOTKEYS_SEND_AUTO_EVENTID 1004

//"Edit hotkey object:" label
#define HOTKEYS_LABEL_OBJECT_X 18
#define HOTKEYS_LABEL_OBJECT_Y 276
#define HOTKEYS_LABEL_OBJECT_TITLE "Edit hotkey object:"

//The object in a box, and the buttons that pick it and choose how it is used
#define HOTKEYS_OBJECT_BOX_X 18
#define HOTKEYS_OBJECT_BOX_Y 292
#define HOTKEYS_OBJECT_BOX_W 52
#define HOTKEYS_OBJECT_BOX_H 52
#define HOTKEYS_OBJECT_BOX_EVENTID 1005
#define HOTKEYS_OBJECT_BUTTON_X 85
#define HOTKEYS_OBJECT_USEBUTTON_X 181
#define HOTKEYS_OBJECT_BUTTON_Y 290
#define HOTKEYS_OBJECT_BUTTON_STEP 24
#define HOTKEYS_SELECT_OBJECT_EVENTID 1006
#define HOTKEYS_CLEAR_OBJECT_EVENTID 1011
#define HOTKEYS_USE_YOURSELF_EVENTID 1012
#define HOTKEYS_USE_TARGET_EVENTID 1013
#define HOTKEYS_CROSSHAIRS_EVENTID 1014

//CAM recorder key: title, the key in a sunken box like the list's, Change key button and info line
#define HOTKEYS_RECORD_SEPARATOR_Y (276 + HOTKEYS_OBJECT_SECTION_H)
#define HOTKEYS_RECORD_TITLE_X 18
#define HOTKEYS_RECORD_TITLE_Y (284 + HOTKEYS_OBJECT_SECTION_H)
#define HOTKEYS_RECORD_TITLE_TEXT "CAM recorder start/stop key:"
#define HOTKEYS_RECORD_BUTTON_TEXT "Change key"
#define HOTKEYS_RECORD_BUTTON_W GUI_UI_BUTTON_86PX_GRAY_UP_W
#define HOTKEYS_RECORD_BUTTON_X (HOTKEYS_WIDTH - 18 - HOTKEYS_RECORD_BUTTON_W)
#define HOTKEYS_RECORD_BUTTON_Y (297 + HOTKEYS_OBJECT_SECTION_H)
#define HOTKEYS_RECORD_BOX_X 18
#define HOTKEYS_RECORD_BOX_Y HOTKEYS_RECORD_BUTTON_Y
#define HOTKEYS_RECORD_BOX_W (HOTKEYS_RECORD_BUTTON_X - 4 - HOTKEYS_RECORD_BOX_X)
#define HOTKEYS_RECORD_BOX_H 20
#define HOTKEYS_RECORD_KEY_X (HOTKEYS_RECORD_BOX_X + 4)
#define HOTKEYS_RECORD_KEY_Y (HOTKEYS_RECORD_BOX_Y + 4)
#define HOTKEYS_RECORD_KEY_EVENTID 1015
#define HOTKEYS_RECORD_BUTTON_EVENTID 1016
#define HOTKEYS_RECORD_INFO_X 18
#define HOTKEYS_RECORD_INFO_Y (320 + HOTKEYS_OBJECT_SECTION_H)
#define HOTKEYS_RECORD_INFO_EVENTID 1017

extern Engine g_engine;

enum HotkeyCapture
{
	HOTKEY_CAPTURE_NONE,
	HOTKEY_CAPTURE_NEW,
	HOTKEY_CAPTURE_CHANGE,
	HOTKEY_CAPTURE_RECORD
};

//The window edits a copy; Ok gives it to the engine, Cancel throws it away
static std::vector<PlayerHotkey> s_editHotkeys;
static SDL_Keycode s_recordKey = SDLK_UNKNOWN;
static Uint16 s_recordMods = KMOD_NONE;
static Sint32 s_currentRow = -1;
static HotkeyCapture s_capture = HOTKEY_CAPTURE_NONE;
static bool s_swallowText = false;

class GUI_HotkeyItemBox : public GUI_Element
{
	public:
		GUI_HotkeyItemBox(iRect boxRect, Uint32 internalID = 0)
		{
			setRect(boxRect);
			m_internalID = internalID;
		}

		~GUI_HotkeyItemBox() = default;

		void setItemData(Uint16 itemId, Uint8 itemSubtype)
		{
			m_item.reset();
			if(itemId != 0)
				m_item.reset(ItemUI::createItemUI(itemId, itemSubtype));
		}

		void render()
		{
			auto& renderer = g_engine.getRender();
			renderer->drawPictureRepeat(GUI_UI_IMAGE, GUI_UI_ICON_HORIZONTAL_LINE_DARK_X, GUI_UI_ICON_HORIZONTAL_LINE_DARK_Y, GUI_UI_ICON_HORIZONTAL_LINE_DARK_W, GUI_UI_ICON_HORIZONTAL_LINE_DARK_H, m_tRect.x1, m_tRect.y1, m_tRect.x2, 1);
			renderer->drawPictureRepeat(GUI_UI_IMAGE, GUI_UI_ICON_VERTICAL_LINE_DARK_X, GUI_UI_ICON_VERTICAL_LINE_DARK_Y, GUI_UI_ICON_VERTICAL_LINE_DARK_W, GUI_UI_ICON_VERTICAL_LINE_DARK_H, m_tRect.x1, m_tRect.y1 + 1, 1, m_tRect.y2 - 1);
			renderer->drawPictureRepeat(GUI_UI_IMAGE, GUI_UI_ICON_HORIZONTAL_LINE_BRIGHT_X, GUI_UI_ICON_HORIZONTAL_LINE_BRIGHT_Y, GUI_UI_ICON_HORIZONTAL_LINE_BRIGHT_W, GUI_UI_ICON_HORIZONTAL_LINE_BRIGHT_H, m_tRect.x1 + 1, m_tRect.y1 + m_tRect.y2 - 1, m_tRect.x2 - 1, 1);
			renderer->drawPictureRepeat(GUI_UI_IMAGE, GUI_UI_ICON_VERTICAL_LINE_BRIGHT_X, GUI_UI_ICON_VERTICAL_LINE_BRIGHT_Y, GUI_UI_ICON_VERTICAL_LINE_BRIGHT_W, GUI_UI_ICON_VERTICAL_LINE_BRIGHT_H, m_tRect.x1 + m_tRect.x2 - 1, m_tRect.y1 + 1, 1, m_tRect.y2 - 2);
			renderer->fillRectangle(m_tRect.x1 + 1, m_tRect.y1 + 1, m_tRect.x2 - 2, m_tRect.y2 - 2, 64, 64, 64, 255);
			if(m_item)
				m_item->render(m_tRect.x1 + 10, m_tRect.y1 + 10, 32);
		}

	protected:
		std::unique_ptr<ItemUI> m_item;
};

static bool isModifierKey(SDL_Keycode key)
{
	switch(key)
	{
		case SDLK_LSHIFT: case SDLK_RSHIFT:
		case SDLK_LCTRL: case SDLK_RCTRL:
		case SDLK_LALT: case SDLK_RALT:
		case SDLK_LGUI: case SDLK_RGUI:
		case SDLK_MODE:
			return true;
		default: return false;
	}
}

static bool isPrintableKey(SDL_Keycode key)
{
	return (!(key & SDLK_SCANCODE_MASK) && key >= SDLK_SPACE && key != SDLK_DELETE);
}

bool UTIL_isTypingHotkey(SDL_Keycode key, Uint16 mods)
{
	//Letters, numbers and the other keys that type, alone or with Shift
	return (isPrintableKey(key) && (mods == KMOD_NONE || mods == KMOD_SHIFT));
}

bool UTIL_canBindHotkey(SDL_Keycode key, Uint16 mods)
{
	if(mods & KMOD_GUI)
		return false;

	if(isModifierKey(key))
		return false;

	switch(key)
	{
		case SDLK_UNKNOWN:
		case SDLK_RETURN:
		case SDLK_RETURN2:
		case SDLK_KP_ENTER:
		case SDLK_ESCAPE:
		case SDLK_CAPSLOCK:
		case SDLK_NUMLOCKCLEAR:
		case SDLK_SCROLLLOCK:
		case SDLK_APPLICATION:
			return false;
		default: break;
	}

	//Walking keys: arrows and keypad walk, with Ctrl they turn; W A S D (Q E Z C diagonal) in the WASD mode
	bool none = (mods == KMOD_NONE);
	bool ctrl = (mods == KMOD_CTRL);
	switch(key)
	{
		case SDLK_UP: case SDLK_DOWN: case SDLK_LEFT: case SDLK_RIGHT:
		case SDLK_KP_8: case SDLK_KP_4: case SDLK_KP_2: case SDLK_KP_6:
		case SDLK_w: case SDLK_a: case SDLK_s: case SDLK_d:
			return !(none || ctrl);
		case SDLK_KP_7: case SDLK_KP_9: case SDLK_KP_1: case SDLK_KP_3:
		case SDLK_q: case SDLK_e: case SDLK_z: case SDLK_c:
			return !none;
		default: break;
	}
	return true;
}

static Sint32 getModifiersOrder(Uint16 mods)
{
	if(mods == KMOD_NONE) return 0;
	if(mods == KMOD_SHIFT) return 1;
	if(mods == KMOD_CTRL) return 2;
	if(mods == KMOD_ALT) return 3;
	if(mods == (KMOD_CTRL | KMOD_SHIFT)) return 4;
	if(mods == (KMOD_ALT | KMOD_SHIFT)) return 5;
	if(mods == (KMOD_CTRL | KMOD_ALT)) return 6;
	return 7;
}

static Sint64 getKeyOrder(SDL_Keycode key)
{
	if(key >= SDLK_F1 && key <= SDLK_F12) return SDL_static_cast(Sint64, key - SDLK_F1);
	if(key >= SDLK_F13 && key <= SDLK_F24) return SDL_static_cast(Sint64, 12 + (key - SDLK_F13));
	if(key >= SDLK_1 && key <= SDLK_9) return SDL_static_cast(Sint64, 100 + (key - SDLK_1));
	if(key == SDLK_0) return 109;
	if(key >= SDLK_a && key <= SDLK_z) return SDL_static_cast(Sint64, 200 + (key - SDLK_a));
	if(key >= SDLK_KP_1 && key <= SDLK_KP_9) return SDL_static_cast(Sint64, 300 + (key - SDLK_KP_1));
	if(key == SDLK_KP_0) return 309;
	return 1000 + SDL_static_cast(Sint64, SDL_static_cast(Uint32, key));
}

static bool hotkeyOrder(const PlayerHotkey& a, const PlayerHotkey& b)
{
	Sint32 modsA = getModifiersOrder(a.modifers), modsB = getModifiersOrder(b.modifers);
	if(modsA != modsB)
		return modsA < modsB;
	if(a.modifers != b.modifers)
		return a.modifers < b.modifers;
	return getKeyOrder(a.keycode) < getKeyOrder(b.keycode);
}

void UTIL_sortHotkeys(std::vector<PlayerHotkey>& hotkeys)
{
	//Like the old fixed list: no modifier first, then Shift, Ctrl, Alt; F-keys, numbers, letters, keypad
	std::stable_sort(hotkeys.begin(), hotkeys.end(), hotkeyOrder);
}

static std::string getKeyName(SDL_Keycode key, Uint16 mods)
{
	std::string name;
	if(mods & KMOD_CTRL)
		name += "Ctrl+";
	if(mods & KMOD_ALT)
		name += "Alt+";
	if(mods & KMOD_SHIFT)
		name += "Shift+";

	if(key >= SDLK_a && key <= SDLK_z)
		name.append(1, SDL_static_cast(char, key - SDLK_a + 'A'));
	else if(key >= 0xE0 && key <= 0xFE && key != 0xF7)
		name.append(1, SDL_static_cast(char, key - 0x20));//Latin-1 letters such as the Swedish å, ä and ö
	else if(key >= 0xA0 && key <= 0xFF)
		name.append(1, SDL_static_cast(char, key));
	else
	{
		const char* keyName = SDL_GetKeyName(key);
		if(keyName && keyName[0] != '\0')
			name += keyName;
		else
			name += "Key " + std::to_string(SDL_static_cast(Sint32, key));
	}
	return name;
}

std::string UTIL_getHotkeyName(SDL_Keycode key, Uint16 mods)
{
	return getKeyName(key, mods);
}

static const char* getClientKeyUse(ClientHotkeys hotkey)
{
	switch(hotkey)
	{
		case CLIENT_HOTKEY_MOVEMENT_MOUNT: return "Mount";
		case CLIENT_HOTKEY_MOVEMENT_STOPACTIONS: return "Stop actions";
		case CLIENT_HOTKEY_DIALOGS_OPENBUGREPORTS: return "Bug report";
		case CLIENT_HOTKEY_DIALOGS_OPENIGNORELIST: return "Ignore list";
		case CLIENT_HOTKEY_DIALOGS_OPENOPTIONS: return "Options";
		case CLIENT_HOTKEY_DIALOGS_OPENHOTKEYS: return "Hotkey window";
		case CLIENT_HOTKEY_DIALOGS_OPENQUESTLOG: return "Quest log";
		case CLIENT_HOTKEY_DIALOGS_OPENTERMINAL: return "Terminal";
		case CLIENT_HOTKEY_WINDOWS_OPENVIPWINDOW: return "VIP list";
		case CLIENT_HOTKEY_WINDOWS_OPENBATTLEWINDOW: return "Battle list";
		case CLIENT_HOTKEY_WINDOWS_OPENSKILLSWINDOW: return "Skills window";
		case CLIENT_HOTKEY_CHAT_CLOSECHANNEL: return "Close channel";
		case CLIENT_HOTKEY_CHAT_NEXTCHANNEL: return "Next channel";
		case CLIENT_HOTKEY_CHAT_PREVIOUSCHANNEL: return "Previous channel";
		case CLIENT_HOTKEY_CHAT_OPENCHANNELLIST: return "Channel list";
		case CLIENT_HOTKEY_CHAT_OPENHELPCHANNEL: return "Help channel";
		case CLIENT_HOTKEY_CHAT_OPENNPCCHANNEL: return "NPC channel";
		case CLIENT_HOTKEY_CHAT_DEFAULTCHANNEL: return "Default channel";
		case CLIENT_HOTKEY_CHAT_TOGGLECHAT: return "Chat on/off";
		case CLIENT_HOTKEY_MINIMAP_CENTER:
		case CLIENT_HOTKEY_MINIMAP_FLOORDOWN:
		case CLIENT_HOTKEY_MINIMAP_FLOORUP:
		case CLIENT_HOTKEY_MINIMAP_SCROLLEAST:
		case CLIENT_HOTKEY_MINIMAP_SCROLLNORTH:
		case CLIENT_HOTKEY_MINIMAP_SCROLLSOUTH:
		case CLIENT_HOTKEY_MINIMAP_SCROLLWEST:
		case CLIENT_HOTKEY_MINIMAP_ZOOMIN:
		case CLIENT_HOTKEY_MINIMAP_ZOOMOUT: return "Map";
		case CLIENT_HOTKEY_UI_TOGGLECREATUREINFO: return "Names and health";
		case CLIENT_HOTKEY_UI_TOGGLEFPSINDICATOR: return "FPS counter";
		case CLIENT_HOTKEY_UI_TOGGLEFULLSCREEN: return "Fullscreen";
		case CLIENT_HOTKEY_COMBAT_SETOFFENSIVE:
		case CLIENT_HOTKEY_COMBAT_SETBALANCED:
		case CLIENT_HOTKEY_COMBAT_SETDEFENSIVE:
		case CLIENT_HOTKEY_COMBAT_TOGGLECHASEMODE:
		case CLIENT_HOTKEY_COMBAT_TOGGLESECUREMODE: return "Combat controls";
		case CLIENT_HOTKEY_PVPMODE_SETDOVE:
		case CLIENT_HOTKEY_PVPMODE_SETREDFIST:
		case CLIENT_HOTKEY_PVPMODE_SETWHITEHAND:
		case CLIENT_HOTKEY_PVPMODE_SETYELLOWHAND: return "PvP mode";
		case CLIENT_HOTKEY_MISC_CHANGEOUTFIT: return "Outfit window";
		case CLIENT_HOTKEY_MISC_NEXTPRESET:
		case CLIENT_HOTKEY_MISC_PREVIOUSPRESET: return "Preset";
		case CLIENT_HOTKEY_MISC_TAKESCREENSHOT: return "Screenshot";
		case CLIENT_HOTKEY_MISC_LENSHELP: return "Help cursor";
		case CLIENT_HOTKEY_MISC_CHANGECHARACTER: return "Character list";
		case CLIENT_HOTKEY_MISC_LOGOUT: return "Logout";
		default: return NULL;
	}
}

static const char* getChatKeyUse(SDL_Keycode key, Uint16 mods)
{
	if(mods == KMOD_CTRL)
	{
		switch(key)
		{
			case SDLK_a: return "Select all";
			case SDLK_x: return "Cut";
			case SDLK_c: return "Copy";
			case SDLK_v: return "Paste";
			default: break;
		}
	}
	else if(mods == KMOD_NONE)
	{
		switch(key)
		{
			case SDLK_BACKSPACE: case SDLK_DELETE: case SDLK_HOME: case SDLK_END: return "Chat editing";
			default: break;
		}
	}
	else if(mods == KMOD_SHIFT)
	{
		switch(key)
		{
			case SDLK_UP: case SDLK_DOWN: return "Chat history";
			case SDLK_LEFT: case SDLK_RIGHT: case SDLK_HOME: case SDLK_END: return "Chat selection";
			default: break;
		}
	}
	return NULL;
}

static std::string describeKey(SDL_Keycode key, Uint16 mods)
{
	if(g_engine.hasWasdWalking() && g_engine.isWasdToggleKey(key, mods))
		return "In use: switches WASD and chat";

	if(UTIL_isTypingHotkey(key, mods))
		return "Only in WASD mode with chat off";

	HotkeyUsage* clientUse = g_engine.getHotkey(key, mods);
	const char* use = (clientUse ? getClientKeyUse(clientUse->hotkey) : NULL);
	if(!use)
		use = getChatKeyUse(key, mods);
	if(use)
		return std::string("Replaces: ") + use;
	return std::string();
}

static const char* getHotkeyItemActionText(Uint8 usageType)
{
	switch(usageType)
	{
		case CLIENT_HOTKEY_ACTION_USEONYOURSELF: return "(use object on yourself)";
		case CLIENT_HOTKEY_ACTION_USEONTARGET: return "(use object on target)";
		case CLIENT_HOTKEY_ACTION_WITHCROSSHAIRS: return "(use object with crosshairs)";
		default: return "(use object)";
	}
}

static const char* getHotkeyItemActionColor(Uint8 usageType)
{
	switch(usageType)
	{
		case CLIENT_HOTKEY_ACTION_USEONYOURSELF: return "\x0E\x99\xFF\x99";
		case CLIENT_HOTKEY_ACTION_USEONTARGET: return "\x0E\xFF\x99\x99";
		case CLIENT_HOTKEY_ACTION_WITHCROSSHAIRS: return "\x0E\xFF\x99\x99";
		default: return "\x0E\xFF\x99\x99";
	}
}

//sendAutomatically=true is drawn white and false grey, selected or not
static std::string buildListEntry(const PlayerHotkey& hotkey)
{
	std::string entry;
	if(hotkey.itemId != 0 && hotkey.text.empty())
	{
		entry += getKeyName(hotkey.keycode, hotkey.modifers);
		entry += ": ";
		entry += getHotkeyItemActionColor(hotkey.itemUsageType);
		entry += getHotkeyItemActionText(hotkey.itemUsageType);
		entry += "\x0F";
		return entry;
	}

	entry += (hotkey.sendAutomatically ? "\x0E\xFF\xFF\xFF" : "\x0E\xAF\xAF\xAF");
	entry += getKeyName(hotkey.keycode, hotkey.modifers);
	entry += ':';
	if(!hotkey.text.empty())
	{
		entry += ' ';
		entry += hotkey.text;
	}
	entry += "\x0F";
	return entry;
}

static Sint32 findRow(SDL_Keycode key, Uint16 mods)
{
	for(size_t i = 0, end = s_editHotkeys.size(); i < end; ++i)
	{
		if(s_editHotkeys[i].keycode == key && s_editHotkeys[i].modifers == mods)
			return SDL_static_cast(Sint32, i);
	}
	return -1;
}

static bool isValidRow(Sint32 row)
{
	return (row >= 0 && SDL_static_cast(size_t, row) < s_editHotkeys.size());
}

//F1 to F12 are always in the list, empty until the player gives them something to do, as in the old
//fixed list. An empty row isn't saved, and a key picked with New or Change key takes an empty row's key.
static void addDefaultRows()
{
	for(SDL_Keycode key = SDLK_F1; key <= SDLK_F12; ++key)
	{
		if(findRow(key, KMOD_NONE) >= 0 || (key == s_recordKey && s_recordMods == KMOD_NONE))
			continue;

		PlayerHotkey defaultRow;
		defaultRow.keycode = key;
		defaultRow.modifers = KMOD_NONE;
		s_editHotkeys.push_back(defaultRow);
	}
	UTIL_sortHotkeys(s_editHotkeys);
}

static std::string getIdleInfo()
{
	return (s_editHotkeys.empty() ? "Press New to add a hotkey" : "Select a row or press New");
}

struct HotkeyControls
{
	GUI_ListBox* list;
	GUI_TextBox* text;
	GUI_CheckBox* check;
	GUI_Label* info;
	GUI_HotkeyItemBox* object;
	GUI_Label* recordKey;
	GUI_Label* recordInfo;
};

static bool getHotkeyControls(GUI_Window* pWindow, HotkeyControls& controls)
{
	controls.list = SDL_static_cast(GUI_ListBox*, pWindow->getChild(HOTKEYS_LIST_EVENTID));
	controls.text = SDL_static_cast(GUI_TextBox*, pWindow->getChild(HOTKEYS_TEXTBOX_EVENTID));
	controls.check = SDL_static_cast(GUI_CheckBox*, pWindow->getChild(HOTKEYS_SEND_AUTO_EVENTID));
	controls.info = SDL_static_cast(GUI_Label*, pWindow->getChild(HOTKEYS_INFO_EVENTID));
	controls.object = SDL_static_cast(GUI_HotkeyItemBox*, pWindow->getChild(HOTKEYS_OBJECT_BOX_EVENTID));
	controls.recordKey = SDL_static_cast(GUI_Label*, pWindow->getChild(HOTKEYS_RECORD_KEY_EVENTID));
	controls.recordInfo = SDL_static_cast(GUI_Label*, pWindow->getChild(HOTKEYS_RECORD_INFO_EVENTID));
	return (controls.list && controls.text && controls.check && controls.info && (controls.object || CLIENT_OBJECT_HOTKEYS == 0) && controls.recordKey && controls.recordInfo);
}

static GUI_Window* getHotkeyWindow()
{
	GUI_Window* pWindow = g_engine.getCurrentWindow();
	if(!pWindow || pWindow->getInternalID() != GUI_WINDOW_HOTKEYS)
		return NULL;
	return pWindow;
}

//Shows the selected row in the text box and checkbox. The element events run later from the event
//queue, so the handlers below only copy the controls into s_currentRow and are safe to run again.
static void showCurrentRow(GUI_Window* pWindow, HotkeyControls& controls)
{
	if(isValidRow(s_currentRow))
	{
		PlayerHotkey& hotkey = s_editHotkeys[s_currentRow];
		controls.text->setText(hotkey.text);
		controls.check->setChecked(hotkey.sendAutomatically);
		if(controls.object)
			controls.object->setItemData(hotkey.itemId, hotkey.itemSubtype);
		controls.info->setName(describeKey(hotkey.keycode, hotkey.modifers));
		pWindow->lockActiveElement(false);
		pWindow->setActiveElement(controls.text);
		pWindow->lockActiveElement(true);
	}
	else
	{
		controls.text->setText(std::string());
		controls.check->setChecked(false);
		if(controls.object)
			controls.object->setItemData(0, 0);
		controls.info->setName(getIdleInfo());
		pWindow->lockActiveElement(false);
		pWindow->setActiveElement(controls.list);
	}
}

static void rebuildList(GUI_Window* pWindow, HotkeyControls& controls, Sint32 select)
{
	controls.list->clear();
	for(std::vector<PlayerHotkey>::iterator it = s_editHotkeys.begin(), end = s_editHotkeys.end(); it != end; ++it)
		controls.list->add(buildListEntry(*it));

	s_currentRow = (isValidRow(select) ? select : -1);
	if(s_currentRow >= 0)
		controls.list->setSelect(s_currentRow);
	showCurrentRow(pWindow, controls);
}

static std::string getRecordKeyName()
{
	return (s_recordKey == SDLK_UNKNOWN ? std::string("No key") : getKeyName(s_recordKey, s_recordMods));
}

static void showRecordKey(HotkeyControls& controls)
{
	controls.recordKey->setName(getRecordKeyName());
	controls.recordInfo->setName(s_recordKey == SDLK_UNKNOWN ? std::string() : describeKey(s_recordKey, s_recordMods));
}

static void startCapture(HotkeyControls& controls, HotkeyCapture capture)
{
	s_capture = capture;
	if(capture == HOTKEY_CAPTURE_RECORD)
		controls.recordInfo->setName("Press the new key (Esc cancels)");
	else
		controls.info->setName("Press the new key (Esc cancels)");
}

//Cancels a key capture that is waiting, putting back the line it changed
static void cancelCapture(GUI_Window* pWindow, HotkeyControls& controls)
{
	HotkeyCapture capture = s_capture;
	s_capture = HOTKEY_CAPTURE_NONE;
	if(capture == HOTKEY_CAPTURE_RECORD)
		showRecordKey(controls);
	else if(capture != HOTKEY_CAPTURE_NONE)
		showCurrentRow(pWindow, controls);
}

bool UTIL_hotkeyKeyDown(SDL_Event& event)
{
	//Any new key press means the text of an earlier captured key has already come or never will
	s_swallowText = false;
	if(s_capture == HOTKEY_CAPTURE_NONE)
		return false;

	GUI_Window* pWindow = getHotkeyWindow();
	HotkeyControls controls;
	if(!pWindow || !getHotkeyControls(pWindow, controls))
	{
		s_capture = HOTKEY_CAPTURE_NONE;
		return false;
	}

	SDL_Keycode key = event.key.keysym.sym;
	Uint16 mods = event.key.keysym.mod;
	if(event.key.repeat != 0 || isModifierKey(key))
		return true;//wait for the key that goes with Shift, Ctrl or Alt

	if(key == SDLK_ESCAPE && mods == KMOD_NONE)
	{
		cancelCapture(pWindow, controls);
		return true;
	}

	HotkeyCapture capture = s_capture;
	s_capture = HOTKEY_CAPTURE_NONE;

	//The key may also type a letter; that text must not end up in the text box
	s_swallowText = true;
	GUI_Label* message = (capture == HOTKEY_CAPTURE_RECORD ? controls.recordInfo : controls.info);
	if(!UTIL_canBindHotkey(key, mods))
	{
		message->setName("That key can't be a hotkey");
		return true;
	}

	Sint32 row = findRow(key, mods);
	bool emptyRow = (row >= 0 && s_editHotkeys[row].isEmpty());
	if(capture == HOTKEY_CAPTURE_RECORD)
	{
		if(row >= 0 && !emptyRow)
		{
			message->setName(getKeyName(key, mods) + " is already a hotkey");
			return true;
		}

		s_recordKey = key;
		s_recordMods = mods;
		if(emptyRow)
		{
			//The empty row on that key gives way to the recorder
			Sint32 select = (s_currentRow == row ? -1 : (s_currentRow > row ? s_currentRow - 1 : s_currentRow));
			s_editHotkeys.erase(s_editHotkeys.begin() + row);
			rebuildList(pWindow, controls, select);
		}
		showRecordKey(controls);
		return true;
	}

	if(key == s_recordKey && mods == s_recordMods)
	{
		message->setName(getKeyName(key, mods) + " starts recordings");
		return true;
	}

	if(capture == HOTKEY_CAPTURE_NEW && emptyRow)
	{
		//The key already has an empty row, such as F1 to F12: use that one
		rebuildList(pWindow, controls, row);
		return true;
	}

	if(row >= 0 && !(capture == HOTKEY_CAPTURE_CHANGE && row == s_currentRow))
	{
		if(!emptyRow)
		{
			controls.info->setName(getKeyName(key, mods) + " is already a hotkey");
			return true;
		}

		//Change key onto an empty row's key: the empty row gives way
		s_editHotkeys.erase(s_editHotkeys.begin() + row);
		if(s_currentRow > row)
			--s_currentRow;
	}

	if(capture == HOTKEY_CAPTURE_NEW)
	{
		PlayerHotkey newHotkey;
		newHotkey.keycode = key;
		newHotkey.modifers = mods;
		s_editHotkeys.push_back(newHotkey);
	}
	else if(isValidRow(s_currentRow))
	{
		s_editHotkeys[s_currentRow].keycode = key;
		s_editHotkeys[s_currentRow].modifers = mods;
	}
	else
		return true;

	UTIL_sortHotkeys(s_editHotkeys);
	rebuildList(pWindow, controls, findRow(key, mods));
	return true;
}

bool UTIL_hotkeyTextInput()
{
	if(s_capture != HOTKEY_CAPTURE_NONE)
		return true;
	if(s_swallowText)
	{
		s_swallowText = false;
		return true;
	}
	return false;
}

void hotkey_Events(Uint32 event, Sint32)
{
	GUI_Window* pWindow = getHotkeyWindow();
	if(!pWindow)
		return;

	HotkeyControls controls;
	if(!getHotkeyControls(pWindow, controls))
		return;

	switch(event)
	{
		case HOTKEYS_CANCEL_EVENTID:
		{
			s_capture = HOTKEY_CAPTURE_NONE;
			g_engine.removeWindow(pWindow);
		}
		break;

		case HOTKEYS_OK_EVENTID:
		{
			s_capture = HOTKEY_CAPTURE_NONE;
			if(isValidRow(s_currentRow))
			{
				s_editHotkeys[s_currentRow].text = controls.text->getActualText();
				s_editHotkeys[s_currentRow].sendAutomatically = controls.check->isChecked();
			}

			//A row without a text or an object does nothing, so it isn't kept
			g_engine.setPlayerHotkeys(s_editHotkeys);
			g_engine.setRecordKey(s_recordKey, s_recordMods);
			g_engine.saveCFG();//at once, so a crash or a hard close does not lose them
			g_engine.removeWindow(pWindow);
		}
		break;

		case HOTKEYS_LIST_EVENTID:
		{
			Sint32 select = controls.list->getSelect();
			if(select == s_currentRow || !isValidRow(select))
				break;

			cancelCapture(pWindow, controls);
			s_currentRow = select;
			showCurrentRow(pWindow, controls);
		}
		break;

		case HOTKEYS_TEXTBOX_EVENTID:
		{
			if(!isValidRow(s_currentRow))
				break;

			PlayerHotkey& hotkey = s_editHotkeys[s_currentRow];
			hotkey.text = controls.text->getActualText();
			if(!hotkey.text.empty() && hotkey.itemId != 0)
			{
				//A hotkey has a text or an object, not both
				hotkey.itemId = 0;
				if(controls.object)
					controls.object->setItemData(0, 0);
			}
			controls.list->set(s_currentRow, buildListEntry(hotkey));
		}
		break;

		case HOTKEYS_SEND_AUTO_EVENTID:
		{
			if(!isValidRow(s_currentRow))
				break;

			PlayerHotkey& hotkey = s_editHotkeys[s_currentRow];
			hotkey.sendAutomatically = controls.check->isChecked();
			controls.list->set(s_currentRow, buildListEntry(hotkey));
			pWindow->setActiveElement(controls.text);//the checkbox click took the focus past the lock
		}
		break;

		case HOTKEYS_NEW_BUTTON_EVENTID:
			cancelCapture(pWindow, controls);
			startCapture(controls, HOTKEY_CAPTURE_NEW);
			break;

		case HOTKEYS_RECORD_BUTTON_EVENTID:
			cancelCapture(pWindow, controls);
			startCapture(controls, HOTKEY_CAPTURE_RECORD);
			break;

		case HOTKEYS_REMOVE_BUTTON_EVENTID:
		{
			cancelCapture(pWindow, controls);
			if(!isValidRow(s_currentRow))
				break;

			s_editHotkeys.erase(s_editHotkeys.begin() + s_currentRow);
			rebuildList(pWindow, controls, -1);
		}
		break;

		case HOTKEYS_CHANGE_BUTTON_EVENTID:
		{
			cancelCapture(pWindow, controls);
			if(isValidRow(s_currentRow))
				startCapture(controls, HOTKEY_CAPTURE_CHANGE);
			else
				controls.info->setName("Select a hotkey first");
		}
		break;

		case HOTKEYS_SELECT_OBJECT_EVENTID:
		{
			cancelCapture(pWindow, controls);
			if(!isValidRow(s_currentRow))
			{
				controls.info->setName("Select a hotkey first");
				break;
			}
			if(!g_engine.isIngame())
			{
				controls.info->setName("Log in to select an object");
				break;
			}

			//The windows close for the click on the object; UTIL_hotkeyObjectPicked opens this one again
			s_editHotkeys[s_currentRow].text = controls.text->getActualText();
			s_editHotkeys[s_currentRow].sendAutomatically = controls.check->isChecked();
			g_engine.removeWindow(pWindow);
			GUI_Window* optionsWindow = g_engine.getWindow(GUI_WINDOW_OPTIONS);
			if(optionsWindow)
				g_engine.removeWindow(optionsWindow);
			g_engine.setAction(CLIENT_ACTION_SEARCHHOTKEY);
		}
		break;

		case HOTKEYS_CLEAR_OBJECT_EVENTID:
		{
			cancelCapture(pWindow, controls);
			if(!isValidRow(s_currentRow))
				break;

			PlayerHotkey& hotkey = s_editHotkeys[s_currentRow];
			hotkey.itemId = 0;
			hotkey.itemSubtype = 0;
			hotkey.itemUsageType = CLIENT_HOTKEY_ACTION_WITHCROSSHAIRS;
			controls.object->setItemData(0, 0);
			controls.list->set(s_currentRow, buildListEntry(hotkey));
		}
		break;

		case HOTKEYS_USE_YOURSELF_EVENTID:
		case HOTKEYS_USE_TARGET_EVENTID:
		case HOTKEYS_CROSSHAIRS_EVENTID:
		{
			cancelCapture(pWindow, controls);
			if(!isValidRow(s_currentRow) || s_editHotkeys[s_currentRow].itemId == 0)
			{
				controls.info->setName("Select an object first");
				break;
			}

			PlayerHotkey& hotkey = s_editHotkeys[s_currentRow];
			if(event == HOTKEYS_USE_YOURSELF_EVENTID)
				hotkey.itemUsageType = CLIENT_HOTKEY_ACTION_USEONYOURSELF;
			else if(event == HOTKEYS_USE_TARGET_EVENTID)
				hotkey.itemUsageType = CLIENT_HOTKEY_ACTION_USEONTARGET;
			else
				hotkey.itemUsageType = CLIENT_HOTKEY_ACTION_WITHCROSSHAIRS;
			controls.list->set(s_currentRow, buildListEntry(hotkey));
		}
		break;

		default: break;
	}
}

static void addObjectButton(GUI_Window* pWindow, Sint32 posX, Sint32 row, const char* text, Uint32 eventId)
{
	GUI_Button* newButton = new GUI_Button(iRect(posX, HOTKEYS_OBJECT_BUTTON_Y + row * HOTKEYS_OBJECT_BUTTON_STEP, GUI_UI_BUTTON_86PX_GRAY_UP_W, GUI_UI_BUTTON_86PX_GRAY_UP_H), text, eventId);
	newButton->setButtonEventCallback(&hotkey_Events, eventId);
	newButton->startEvents();
	pWindow->addChild(newButton);
}

static GUI_Window* openHotkeyWindow()
{
	GUI_Window* pWindow = g_engine.getWindow(GUI_WINDOW_HOTKEYS);
	if(pWindow)
		g_engine.removeWindow(pWindow);

	s_currentRow = -1;
	s_capture = HOTKEY_CAPTURE_NONE;
	s_swallowText = false;

	GUI_Window* newWindow = new GUI_Window(iRect(0, 0, HOTKEYS_WIDTH, HOTKEYS_HEIGHT), HOTKEYS_TITLE, GUI_WINDOW_HOTKEYS);

	GUI_Label* newLabel = new GUI_Label(iRect(HOTKEYS_LABEL_LIST_X, HOTKEYS_LABEL_LIST_Y, 0, 0), HOTKEYS_LABEL_LIST_TITLE);
	newWindow->addChild(newLabel);

	//Hotkey list - no row selected until the player clicks one or presses an arrow key
	GUI_ListBox* newListBox = new GUI_ListBox(iRect(HOTKEYS_LIST_X, HOTKEYS_LIST_Y, HOTKEYS_LIST_W, HOTKEYS_LIST_H), HOTKEYS_LIST_EVENTID);
	for(std::vector<PlayerHotkey>::iterator it = s_editHotkeys.begin(), end = s_editHotkeys.end(); it != end; ++it)
		newListBox->add(buildListEntry(*it));
	newListBox->setEventCallback(&hotkey_Events, HOTKEYS_LIST_EVENTID);
	newListBox->startEvents();
	newWindow->addChild(newListBox);
	newWindow->setActiveElement(newListBox);

	GUI_Button* newButton = new GUI_Button(iRect(HOTKEYS_NEW_BUTTON_X, HOTKEYS_KEYBUTTONS_Y, HOTKEYS_NEW_BUTTON_W, GUI_UI_BUTTON_43PX_GRAY_UP_H), HOTKEYS_NEW_BUTTON_TEXT, HOTKEYS_NEW_BUTTON_EVENTID);
	newButton->setButtonEventCallback(&hotkey_Events, HOTKEYS_NEW_BUTTON_EVENTID);
	newButton->startEvents();
	newWindow->addChild(newButton);

	newButton = new GUI_Button(iRect(HOTKEYS_REMOVE_BUTTON_X, HOTKEYS_KEYBUTTONS_Y, HOTKEYS_REMOVE_BUTTON_W, GUI_UI_BUTTON_43PX_GRAY_UP_H), HOTKEYS_REMOVE_BUTTON_TEXT, HOTKEYS_REMOVE_BUTTON_EVENTID);
	newButton->setButtonEventCallback(&hotkey_Events, HOTKEYS_REMOVE_BUTTON_EVENTID);
	newButton->startEvents();
	newWindow->addChild(newButton);

	newButton = new GUI_Button(iRect(HOTKEYS_CHANGE_BUTTON_X, HOTKEYS_KEYBUTTONS_Y, HOTKEYS_CHANGE_BUTTON_W, GUI_UI_BUTTON_86PX_GRAY_UP_H), HOTKEYS_CHANGE_BUTTON_TEXT, HOTKEYS_CHANGE_BUTTON_EVENTID);
	newButton->setButtonEventCallback(&hotkey_Events, HOTKEYS_CHANGE_BUTTON_EVENTID);
	newButton->startEvents();
	newWindow->addChild(newButton);

	newLabel = new GUI_Label(iRect(HOTKEYS_INFO_X, HOTKEYS_INFO_Y, 0, 0), getIdleInfo(), HOTKEYS_INFO_EVENTID);
	newWindow->addChild(newLabel);

	newLabel = new GUI_Label(iRect(HOTKEYS_LABEL_TEXT_X, HOTKEYS_LABEL_TEXT_Y, 0, 0), HOTKEYS_LABEL_TEXT_TITLE);
	newWindow->addChild(newLabel);

	GUI_TextBox* newTextBox = new GUI_TextBox(iRect(HOTKEYS_TEXTBOX_X, HOTKEYS_TEXTBOX_Y, HOTKEYS_TEXTBOX_W, HOTKEYS_TEXTBOX_H), std::string(), HOTKEYS_TEXTBOX_EVENTID);
	newTextBox->setTextEventCallback(&hotkey_Events, HOTKEYS_TEXTBOX_EVENTID);
	newTextBox->startEvents();
	newWindow->addChild(newTextBox);

	GUI_CheckBox* newCheckBox = new GUI_CheckBox(iRect(HOTKEYS_SEND_AUTO_X, HOTKEYS_SEND_AUTO_Y, HOTKEYS_SEND_AUTO_W, HOTKEYS_SEND_AUTO_H), HOTKEYS_SEND_AUTO_TEXT, false, HOTKEYS_SEND_AUTO_EVENTID);
	newCheckBox->setBoxEventCallback(&hotkey_Events, HOTKEYS_SEND_AUTO_EVENTID);
	newCheckBox->startEvents();
	newWindow->addChild(newCheckBox);

	#if CLIENT_OBJECT_HOTKEYS > 0
	newLabel = new GUI_Label(iRect(HOTKEYS_LABEL_OBJECT_X, HOTKEYS_LABEL_OBJECT_Y, 0, 0), HOTKEYS_LABEL_OBJECT_TITLE);
	newWindow->addChild(newLabel);

	GUI_HotkeyItemBox* newItemBox = new GUI_HotkeyItemBox(iRect(HOTKEYS_OBJECT_BOX_X, HOTKEYS_OBJECT_BOX_Y, HOTKEYS_OBJECT_BOX_W, HOTKEYS_OBJECT_BOX_H), HOTKEYS_OBJECT_BOX_EVENTID);
	newWindow->addChild(newItemBox);

	addObjectButton(newWindow, HOTKEYS_OBJECT_BUTTON_X, 0, "Select Object", HOTKEYS_SELECT_OBJECT_EVENTID);
	addObjectButton(newWindow, HOTKEYS_OBJECT_BUTTON_X, 1, "Clear Object", HOTKEYS_CLEAR_OBJECT_EVENTID);
	addObjectButton(newWindow, HOTKEYS_OBJECT_USEBUTTON_X, 0, "Use on yourself", HOTKEYS_USE_YOURSELF_EVENTID);
	addObjectButton(newWindow, HOTKEYS_OBJECT_USEBUTTON_X, 1, "Use on target", HOTKEYS_USE_TARGET_EVENTID);
	addObjectButton(newWindow, HOTKEYS_OBJECT_USEBUTTON_X, 2, "With crosshairs", HOTKEYS_CROSSHAIRS_EVENTID);
	#endif

	//CAM recorder key, kept apart from the hotkey list
	GUI_Separator* newSeparator = new GUI_Separator(iRect(13, HOTKEYS_RECORD_SEPARATOR_Y, HOTKEYS_WIDTH - 26, 2));
	newWindow->addChild(newSeparator);

	newLabel = new GUI_Label(iRect(HOTKEYS_RECORD_TITLE_X, HOTKEYS_RECORD_TITLE_Y, 0, 0), HOTKEYS_RECORD_TITLE_TEXT);
	newWindow->addChild(newLabel);

	GUI_Grouper* newRecordBox = new GUI_Grouper(iRect(HOTKEYS_RECORD_BOX_X, HOTKEYS_RECORD_BOX_Y, HOTKEYS_RECORD_BOX_W, HOTKEYS_RECORD_BOX_H));
	newRecordBox->setFill(true);
	newWindow->addChild(newRecordBox);

	newLabel = new GUI_Label(iRect(HOTKEYS_RECORD_KEY_X, HOTKEYS_RECORD_KEY_Y, 0, 0), getRecordKeyName(), HOTKEYS_RECORD_KEY_EVENTID, 255, 255, 255);
	newWindow->addChild(newLabel);

	newButton = new GUI_Button(iRect(HOTKEYS_RECORD_BUTTON_X, HOTKEYS_RECORD_BUTTON_Y, HOTKEYS_RECORD_BUTTON_W, GUI_UI_BUTTON_86PX_GRAY_UP_H), HOTKEYS_RECORD_BUTTON_TEXT, HOTKEYS_RECORD_BUTTON_EVENTID);
	newButton->setButtonEventCallback(&hotkey_Events, HOTKEYS_RECORD_BUTTON_EVENTID);
	newButton->startEvents();
	newWindow->addChild(newButton);

	newLabel = new GUI_Label(iRect(HOTKEYS_RECORD_INFO_X, HOTKEYS_RECORD_INFO_Y, 0, 0), (s_recordKey == SDLK_UNKNOWN ? std::string() : describeKey(s_recordKey, s_recordMods)), HOTKEYS_RECORD_INFO_EVENTID);
	newWindow->addChild(newLabel);

	newSeparator = new GUI_Separator(iRect(13, HOTKEYS_HEIGHT - 40, HOTKEYS_WIDTH - 26, 2));
	newWindow->addChild(newSeparator);

	newButton = new GUI_Button(iRect(HOTKEYS_WIDTH - 56, HOTKEYS_HEIGHT - 30, GUI_UI_BUTTON_43PX_GRAY_UP_W, GUI_UI_BUTTON_43PX_GRAY_UP_H), "Cancel", CLIENT_GUI_ESCAPE_TRIGGER);
	newButton->setButtonEventCallback(&hotkey_Events, HOTKEYS_CANCEL_EVENTID);
	newButton->startEvents();
	newWindow->addChild(newButton);

	newButton = new GUI_Button(iRect(HOTKEYS_WIDTH - 109, HOTKEYS_HEIGHT - 30, GUI_UI_BUTTON_43PX_GRAY_UP_W, GUI_UI_BUTTON_43PX_GRAY_UP_H), "Ok", CLIENT_GUI_ENTER_TRIGGER);
	newButton->setButtonEventCallback(&hotkey_Events, HOTKEYS_OK_EVENTID);
	newButton->startEvents();
	newWindow->addChild(newButton);

	g_engine.addWindow(newWindow, true);
	return newWindow;
}

void UTIL_hotkeyOptions()
{
	s_editHotkeys = g_engine.getPlayerHotkeys();
	s_recordKey = g_engine.getRecordKey();
	s_recordMods = g_engine.getRecordMods();
	addDefaultRows();
	openHotkeyWindow();
}

void UTIL_hotkeyObjectPicked(Uint16 itemId, Uint8 itemSubtype)
{
	//Back from the click on an object: the edits made before it are still here
	Sint32 row = s_currentRow;
	if(itemId != 0 && isValidRow(row))
	{
		PlayerHotkey& hotkey = s_editHotkeys[row];
		hotkey.text.clear();
		hotkey.itemId = itemId;
		hotkey.itemSubtype = itemSubtype;
	}

	GUI_Window* pWindow = openHotkeyWindow();
	HotkeyControls controls;
	if(getHotkeyControls(pWindow, controls))
		rebuildList(pWindow, controls, row);
}
