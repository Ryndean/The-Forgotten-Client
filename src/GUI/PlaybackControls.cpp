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

#include "PlaybackControls.h"
#include "GUI_UTIL.h"
#include "../engine.h"
#include "../player.h"
#include "../GUI_Elements/GUI_Panel.h"
#include "../GUI_Elements/GUI_PanelWindow.h"
#include "../GUI_Elements/GUI_Button.h"
#include "../GUI_Elements/GUI_Label.h"

#define PLAYBACKCONTROLS_WIDTH (GAME_PANEL_FIXED_WIDTH - 4)
#define PLAYBACKCONTROLS_HEIGHT 98

#define PLAYBACKCONTROLS_LABEL_TIME_ID 4001
#define PLAYBACKCONTROLS_LABEL_SPEED_ID 4002

#define PLAYBACKCONTROLS_PAUSE_EVENTID 3000
#define PLAYBACKCONTROLS_SPEEDDOWN_EVENTID 3001
#define PLAYBACKCONTROLS_SPEEDUP_EVENTID 3002
#define PLAYBACKCONTROLS_EXIT_EVENTID 3003

extern Engine g_engine;
extern Player g_player;

void playbackControls_Events(Uint32 event, Sint32)
{
	switch(event)
	{
		case PLAYBACKCONTROLS_PAUSE_EVENTID: g_player.togglePause(); break;
		case PLAYBACKCONTROLS_SPEEDDOWN_EVENTID: g_player.decreaseSpeed(); break;
		case PLAYBACKCONTROLS_SPEEDUP_EVENTID: g_player.increaseSpeed(); break;
		case PLAYBACKCONTROLS_EXIT_EVENTID: g_player.requestStop(); break;
		default: break;
	}
}

void UTIL_createPlaybackControls()
{
	GUI_PanelWindow* pPanel = g_engine.getPanel(GUI_PANEL_WINDOW_PLAYBACK_CONTROLS);
	if(pPanel)
		return;

	GUI_PanelWindow* newWindow = new GUI_PanelWindow(iRect(0, 0, PLAYBACKCONTROLS_WIDTH, PLAYBACKCONTROLS_HEIGHT), true, GUI_PANEL_WINDOW_PLAYBACK_CONTROLS, true);

	GUI_Label* newLabel = new GUI_Label(iRect(4, 15, 0, 0), "Time: 00:00 / 00:00", PLAYBACKCONTROLS_LABEL_TIME_ID);
	newWindow->addChild(newLabel);
	newLabel = new GUI_Label(iRect(4, 29, 0, 0), "Speed: 1.00x", PLAYBACKCONTROLS_LABEL_SPEED_ID);
	newWindow->addChild(newLabel);

	GUI_Button* newButton = new GUI_Button(iRect(2, 45, GUI_UI_BUTTON_43PX_GRAY_UP_W, GUI_UI_BUTTON_43PX_GRAY_UP_H), "Pause");
	newButton->setButtonEventCallback(&playbackControls_Events, PLAYBACKCONTROLS_PAUSE_EVENTID);
	newButton->startEvents();
	newWindow->addChild(newButton);
	newButton = new GUI_Button(iRect(47, 45, GUI_UI_BUTTON_34PX_GRAY_UP_W, GUI_UI_BUTTON_34PX_GRAY_UP_H), "-");
	newButton->setButtonEventCallback(&playbackControls_Events, PLAYBACKCONTROLS_SPEEDDOWN_EVENTID);
	newButton->startEvents();
	newWindow->addChild(newButton);
	newButton = new GUI_Button(iRect(83, 45, GUI_UI_BUTTON_34PX_GRAY_UP_W, GUI_UI_BUTTON_34PX_GRAY_UP_H), "+");
	newButton->setButtonEventCallback(&playbackControls_Events, PLAYBACKCONTROLS_SPEEDUP_EVENTID);
	newButton->startEvents();
	newWindow->addChild(newButton);

	newButton = new GUI_Button(iRect(2, 69, GUI_UI_BUTTON_86PX_GRAY_UP_W, GUI_UI_BUTTON_86PX_GRAY_UP_H), "Exit Playback");
	newButton->setButtonEventCallback(&playbackControls_Events, PLAYBACKCONTROLS_EXIT_EVENTID);
	newButton->startEvents();
	newWindow->addChild(newButton);

	if(!g_engine.addToPanel(newWindow))
		delete newWindow;
}

void UTIL_updatePlaybackControls()
{
	GUI_PanelWindow* pPanel = g_engine.getPanel(GUI_PANEL_WINDOW_PLAYBACK_CONTROLS);
	if(!pPanel)
		return;

	if(!g_player.isPlaying())
	{
		GUI_Panel* parent = pPanel->getParent();
		if(parent)
			parent->removePanel(pPanel);
		return;
	}

	GUI_Label* timeLabel = SDL_reinterpret_cast(GUI_Label*, pPanel->getChild(PLAYBACKCONTROLS_LABEL_TIME_ID));
	if(timeLabel)
	{
		Uint32 elapsed = g_player.getElapsedMs() / 1000;
		Uint32 total = g_player.getTotalDurationMs() / 1000;
		SDL_snprintf(g_buffer, sizeof(g_buffer), "Time: %02u:%02u / %02u:%02u", elapsed / 60, elapsed % 60, total / 60, total % 60);
		timeLabel->setName(g_buffer);
	}

	GUI_Label* speedLabel = SDL_reinterpret_cast(GUI_Label*, pPanel->getChild(PLAYBACKCONTROLS_LABEL_SPEED_ID));
	if(speedLabel)
	{
		SDL_snprintf(g_buffer, sizeof(g_buffer), "Speed: %.2fx%s", g_player.getSpeed(), (g_player.isPaused() ? " (Paused)" : ""));
		speedLabel->setName(g_buffer);
	}
}
