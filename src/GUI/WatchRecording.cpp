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
#include "PlaybackControls.h"
#include "../engine.h"
#include "../player.h"
#include "../protocol.h"

#if defined(__WIN32__)
#include <commdlg.h>
#include <SDL2/SDL_syswm.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#include "../GUI_Elements/GUI_Window.h"
#include "../GUI_Elements/GUI_Button.h"
#include "../GUI_Elements/GUI_Separator.h"
#include "../GUI_Elements/GUI_ListBox.h"
#include "../GUI_Elements/GUI_Label.h"
#endif

extern Engine g_engine;
extern Player g_player;

static void startWatching(const std::string& filePath)
{
	if(!g_player.loadRecording(filePath))
	{
		UTIL_messageBox("Watch Recording", "Failed to load recording file. It may be corrupt or from an incompatible version.");
		return;
	}

	//Before the first login the sprite and item files aren't loaded yet
	if(!UTIL_ensureGameAssetsLoaded())
		return;

	//The messages of another Tibia version (7.72, 8.60 and so on) can't be read.
	if(g_player.getClientVersion() != Protocol::getClientVersion())
	{
		SDL_snprintf(g_buffer, sizeof(g_buffer), "This recording is from a Tibia %u.%02u server.\nThis client is set to Tibia %u.%02u.", g_player.getClientVersion() / 100, g_player.getClientVersion() % 100, Protocol::getClientVersion() / 100, Protocol::getClientVersion() % 100);
		UTIL_messageBox("Watch Recording", g_buffer);
		return;
	}

	g_player.startPlayback();
	UTIL_createPlaybackControls();
}

#if !defined(__WIN32__)
//Linux has no system file picker here, so the recordings in the settings folder are listed instead
#define WATCHRECORDING_TITLE "Watch Recording"
#define WATCHRECORDING_WIDTH 300
#define WATCHRECORDING_HEIGHT 270
#define WATCHRECORDING_LABEL_TEXT "Recordings, newest first:"
#define WATCHRECORDING_LIST_X 18
#define WATCHRECORDING_LIST_Y 30
#define WATCHRECORDING_LIST_W (WATCHRECORDING_WIDTH - 36)
#define WATCHRECORDING_LIST_H 160
#define WATCHRECORDING_FOLDER_Y 196
#define WATCHRECORDING_LIST_EVENTID 1000
#define WATCHRECORDING_WATCH_EVENTID 1001
#define WATCHRECORDING_CANCEL_EVENTID 1002

struct RecordingFile
{
	std::string name;
	time_t modified;
};

static std::vector<std::string> s_recordingFiles;

static bool newestFirst(const RecordingFile& a, const RecordingFile& b)
{
	if(a.modified != b.modified)
		return a.modified > b.modified;
	return a.name > b.name;
}

//"recording_<character>_<unix time>.rec" as the recorder names them becomes "2026-12-13 14:05  Character",
//date first so a long name is what gets cut at the edge of the list
static std::string describeRecording(const std::string& fileName)
{
	std::string base = fileName.substr(0, fileName.length() - 4);
	if(base.compare(0, 10, "recording_") == 0)
		base = base.substr(10);

	size_t split = base.rfind('_');
	if(split != std::string::npos && split > 0 && split + 1 < base.length() && base.find_first_not_of("0123456789", split + 1) == std::string::npos)
	{
		time_t startTime = SDL_static_cast(time_t, SDL_strtoll(base.substr(split + 1).c_str(), NULL, 10));
		struct tm* local = localtime(&startTime);
		if(local)
		{
			char date[32];
			strftime(date, sizeof(date), "%Y-%m-%d %H:%M", local);
			return std::string(date) + "  " + base.substr(0, split);
		}
	}
	return base;
}

static std::string getRecordingFolder()
{
	//Shown with ~ for the home folder, without the trailing slash
	std::string folder = g_prefPath;
	if(!folder.empty() && folder[folder.length() - 1] == '/')
		folder.erase(folder.length() - 1);

	const char* home = SDL_getenv("HOME");
	if(home && home[0] != '\0')
	{
		std::string homeFolder(home);
		if(folder.compare(0, homeFolder.length(), homeFolder) == 0 && (folder.length() == homeFolder.length() || folder[homeFolder.length()] == '/'))
			folder = "~" + folder.substr(homeFolder.length());
	}
	return folder;
}

void watchRecording_Events(Uint32 event, Sint32 status)
{
	GUI_Window* pWindow = g_engine.getCurrentWindow();
	if(!pWindow || pWindow->getInternalID() != GUI_WINDOW_WATCHRECORDING)
		return;

	if(event == WATCHRECORDING_CANCEL_EVENTID)
	{
		g_engine.removeWindow(pWindow);
		return;
	}

	//Watch, Enter, or a double click on a row (the list reports it as a negative status)
	if(event == WATCHRECORDING_WATCH_EVENTID || (event == WATCHRECORDING_LIST_EVENTID && status < 0))
	{
		GUI_ListBox* pList = SDL_static_cast(GUI_ListBox*, pWindow->getChild(WATCHRECORDING_LIST_EVENTID));
		Sint32 select = (pList ? pList->getSelect() : -1);
		if(select < 0 || SDL_static_cast(size_t, select) >= s_recordingFiles.size())
			return;

		std::string filePath = g_prefPath + s_recordingFiles[SDL_static_cast(size_t, select)];
		g_engine.removeWindow(pWindow);
		startWatching(filePath);
	}
}
#endif

void UTIL_watchRecording()
{
	#if defined(__WIN32__)
	SDL_SysWMinfo windowinfo;
	SDL_VERSION(&windowinfo.version);
	SDL_GetWindowWMInfo(g_engine.m_window, &windowinfo);

	//SDL's paths are UTF-8, Windows' are UTF-16: a user name with other letters than a to z is in the path
	wchar_t folder[MAX_PATH] = {0};
	MultiByteToWideChar(CP_UTF8, 0, g_prefPath.c_str(), -1, folder, MAX_PATH);

	wchar_t filePath[MAX_PATH] = {0};
	OPENFILENAMEW ofn;
	SDL_zero(ofn);
	ofn.lStructSize = sizeof(ofn);
	ofn.hwndOwner = windowinfo.info.win.window;
	ofn.lpstrFilter = L"Recording Files (*.rec)\0*.rec\0All Files (*.*)\0*.*\0";
	ofn.lpstrFile = filePath;
	ofn.nMaxFile = MAX_PATH;
	ofn.lpstrInitialDir = folder;
	ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
	if(!GetOpenFileNameW(&ofn))
		return;

	char utf8Path[MAX_PATH * 4] = {0};
	if(WideCharToMultiByte(CP_UTF8, 0, filePath, -1, utf8Path, sizeof(utf8Path), NULL, NULL) > 0)
		startWatching(utf8Path);
	#else
	GUI_Window* pWindow = g_engine.getWindow(GUI_WINDOW_WATCHRECORDING);
	if(pWindow)
		g_engine.removeWindow(pWindow);

	std::vector<RecordingFile> files;
	DIR* dir = opendir(g_prefPath.c_str());
	if(dir)
	{
		struct dirent* entry;
		while((entry = readdir(dir)) != NULL)
		{
			std::string name(entry->d_name);
			if(name.length() <= 4 || name.compare(name.length() - 4, 4, ".rec") != 0)
				continue;

			struct stat info;
			std::string path = g_prefPath + name;
			if(stat(path.c_str(), &info) != 0 || !S_ISREG(info.st_mode))
				continue;

			RecordingFile file;
			file.name = name;
			file.modified = info.st_mtime;
			files.push_back(file);
		}
		closedir(dir);
	}

	if(files.empty())
	{
		UTIL_messageBox("Watch Recording", "No recordings found in " + getRecordingFolder() + ".\nStart one in game with the CAM recorder key (Ctrl+F9 by default).");
		return;
	}

	std::sort(files.begin(), files.end(), newestFirst);
	s_recordingFiles.clear();
	for(std::vector<RecordingFile>::iterator it = files.begin(), end = files.end(); it != end; ++it)
		s_recordingFiles.push_back(it->name);

	GUI_Window* newWindow = new GUI_Window(iRect(0, 0, WATCHRECORDING_WIDTH, WATCHRECORDING_HEIGHT), WATCHRECORDING_TITLE, GUI_WINDOW_WATCHRECORDING);
	GUI_Label* newLabel = new GUI_Label(iRect(18, 18, 0, 0), WATCHRECORDING_LABEL_TEXT);
	newWindow->addChild(newLabel);

	GUI_ListBox* newListBox = new GUI_ListBox(iRect(WATCHRECORDING_LIST_X, WATCHRECORDING_LIST_Y, WATCHRECORDING_LIST_W, WATCHRECORDING_LIST_H), WATCHRECORDING_LIST_EVENTID);
	for(std::vector<std::string>::iterator it = s_recordingFiles.begin(), end = s_recordingFiles.end(); it != end; ++it)
		newListBox->add(describeRecording(*it));
	newListBox->setSelect(0);
	newListBox->setEventCallback(&watchRecording_Events, WATCHRECORDING_LIST_EVENTID);
	newListBox->startEvents();
	newWindow->addChild(newListBox);
	newWindow->setActiveElement(newListBox);

	newLabel = new GUI_Label(iRect(18, WATCHRECORDING_FOLDER_Y, 0, 0), "Folder: " + getRecordingFolder());
	newWindow->addChild(newLabel);

	GUI_Separator* newSeparator = new GUI_Separator(iRect(13, WATCHRECORDING_HEIGHT - 40, WATCHRECORDING_WIDTH - 26, 2));
	newWindow->addChild(newSeparator);

	GUI_Button* newButton = new GUI_Button(iRect(WATCHRECORDING_WIDTH - 56, WATCHRECORDING_HEIGHT - 30, GUI_UI_BUTTON_43PX_GRAY_UP_W, GUI_UI_BUTTON_43PX_GRAY_UP_H), "Cancel", CLIENT_GUI_ESCAPE_TRIGGER);
	newButton->setButtonEventCallback(&watchRecording_Events, WATCHRECORDING_CANCEL_EVENTID);
	newButton->startEvents();
	newWindow->addChild(newButton);

	newButton = new GUI_Button(iRect(WATCHRECORDING_WIDTH - 109, WATCHRECORDING_HEIGHT - 30, GUI_UI_BUTTON_43PX_GRAY_UP_W, GUI_UI_BUTTON_43PX_GRAY_UP_H), "Watch", CLIENT_GUI_ENTER_TRIGGER);
	newButton->setButtonEventCallback(&watchRecording_Events, WATCHRECORDING_WATCH_EVENTID);
	newButton->startEvents();
	newWindow->addChild(newButton);

	g_engine.addWindow(newWindow, true);
	#endif
}
