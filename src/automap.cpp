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

#include "automap.h"
#include "engine.h"

Automap g_automap;

extern Engine g_engine;

AutomapArea::AutomapArea(Uint16 x, Uint16 y, Uint8 z, Uint32 area)
{
	m_basepos.x = (x & 0xFF00);
	m_basepos.y = (y & 0xFF00);
	m_basepos.z = (z & 0xFF);
	m_currentArea = area;
	m_recreate = false;

	SDL_snprintf(g_buffer, sizeof(g_buffer), "%03d%03d%02d.map", (m_basepos.x / 256), (m_basepos.y / 256), m_basepos.z);
	m_fileName.assign(g_mapPath);
	m_fileName.append(g_buffer);

	load();
}

AutomapArea::~AutomapArea()
{
	save();
	m_marks.clear();
}

// The real 7.72 client's automap: zoom / 2 pixels per square, and the square the view is centred on
// sits at the view's middle pixel. Integer division as in the original
static inline Sint32 automapPixel(Sint32 square, Sint32 centre, Sint32 zoom, Sint32 half)
{
	return ((square - centre) * zoom) / 2 + half;
}

MapMark* AutomapArea::getMark(Sint32 zoom, Sint32 cx, Sint32 cy, Sint32 w, Sint32 h, Sint32 x, Sint32 y)
{
	for(std::vector<MapMark>::reverse_iterator it = m_marks.rbegin(), end = m_marks.rend(); it != end; ++it)
	{
		MapMark& mark = (*it);
		Sint32 px = automapPixel(mark.x, cx, zoom, w / 2);
		Sint32 py = automapPixel(mark.y, cy, zoom, h / 2);
		if(px < 0 || px >= w || py < 0 || py >= h)
			continue;

		iRect irect = iRect(px - 5, py - 5, GUI_UI_ICON_MINIMAP_MARK_TICK_W, GUI_UI_ICON_MINIMAP_MARK_TICK_H);
		if(irect.isPointInside(x, y))
			return &mark;
	}
	return NULL;
}

void AutomapArea::render(Sint32 x, Sint32 y, Sint32 w, Sint32 h, Sint32 sx, Sint32 sy, Sint32 sw, Sint32 sh)
{
	g_engine.getRender()->drawAutomapTile(m_currentArea, m_recreate, m_color, x, y, w, h, sx, sy, sw, sh);
}

void AutomapArea::renderMark(Uint8 type, Sint32 x, Sint32 y)
{
	auto& renderer = g_engine.getRender();
	switch(type)
	{
		case MAPMARK_TICK: renderer->drawPicture(GUI_UI_IMAGE, GUI_UI_ICON_MINIMAP_MARK_TICK_X, GUI_UI_ICON_MINIMAP_MARK_TICK_Y, x, y, GUI_UI_ICON_MINIMAP_MARK_TICK_W, GUI_UI_ICON_MINIMAP_MARK_TICK_H); break;
		case MAPMARK_QUESTION: renderer->drawPicture(GUI_UI_IMAGE, GUI_UI_ICON_MINIMAP_MARK_QUESTION_X, GUI_UI_ICON_MINIMAP_MARK_QUESTION_Y, x, y, GUI_UI_ICON_MINIMAP_MARK_QUESTION_W, GUI_UI_ICON_MINIMAP_MARK_QUESTION_H); break;
		case MAPMARK_EXCLAMATION: renderer->drawPicture(GUI_UI_IMAGE, GUI_UI_ICON_MINIMAP_MARK_EXCLAMATION_X, GUI_UI_ICON_MINIMAP_MARK_EXCLAMATION_Y, x, y, GUI_UI_ICON_MINIMAP_MARK_EXCLAMATION_W, GUI_UI_ICON_MINIMAP_MARK_EXCLAMATION_H); break;
		case MAPMARK_STAR: renderer->drawPicture(GUI_UI_IMAGE, GUI_UI_ICON_MINIMAP_MARK_STAR_X, GUI_UI_ICON_MINIMAP_MARK_STAR_Y, x, y, GUI_UI_ICON_MINIMAP_MARK_STAR_W, GUI_UI_ICON_MINIMAP_MARK_STAR_H); break;
		case MAPMARK_CROSS: renderer->drawPicture(GUI_UI_IMAGE, GUI_UI_ICON_MINIMAP_MARK_CROSS_X, GUI_UI_ICON_MINIMAP_MARK_CROSS_Y, x, y, GUI_UI_ICON_MINIMAP_MARK_CROSS_W, GUI_UI_ICON_MINIMAP_MARK_CROSS_H); break;
		case MAPMARK_TEMPLE: renderer->drawPicture(GUI_UI_IMAGE, GUI_UI_ICON_MINIMAP_MARK_TEMPLE_X, GUI_UI_ICON_MINIMAP_MARK_TEMPLE_Y, x, y, GUI_UI_ICON_MINIMAP_MARK_TEMPLE_W, GUI_UI_ICON_MINIMAP_MARK_TEMPLE_H); break;
		case MAPMARK_KISS: renderer->drawPicture(GUI_UI_IMAGE, GUI_UI_ICON_MINIMAP_MARK_KISS_X, GUI_UI_ICON_MINIMAP_MARK_KISS_Y, x, y, GUI_UI_ICON_MINIMAP_MARK_KISS_W, GUI_UI_ICON_MINIMAP_MARK_KISS_H); break;
		case MAPMARK_REDNORTH: renderer->drawPicture(GUI_UI_IMAGE, GUI_UI_ICON_MINIMAP_MARK_REDNORTH_X, GUI_UI_ICON_MINIMAP_MARK_REDNORTH_Y, x, y, GUI_UI_ICON_MINIMAP_MARK_REDNORTH_W, GUI_UI_ICON_MINIMAP_MARK_REDNORTH_H); break;
		case MAPMARK_REDEAST: renderer->drawPicture(GUI_UI_IMAGE, GUI_UI_ICON_MINIMAP_MARK_REDEAST_X, GUI_UI_ICON_MINIMAP_MARK_REDEAST_Y, x, y, GUI_UI_ICON_MINIMAP_MARK_REDEAST_W, GUI_UI_ICON_MINIMAP_MARK_REDEAST_H); break;
		case MAPMARK_GREENNORTH: renderer->drawPicture(GUI_UI_IMAGE, GUI_UI_ICON_MINIMAP_MARK_GREENNORTH_X, GUI_UI_ICON_MINIMAP_MARK_GREENNORTH_Y, x, y, GUI_UI_ICON_MINIMAP_MARK_GREENNORTH_W, GUI_UI_ICON_MINIMAP_MARK_GREENNORTH_H); break;
		case MAPMARK_SHOVEL: renderer->drawPicture(GUI_UI_IMAGE, GUI_UI_ICON_MINIMAP_MARK_SHOVEL_X, GUI_UI_ICON_MINIMAP_MARK_SHOVEL_Y, x, y, GUI_UI_ICON_MINIMAP_MARK_SHOVEL_W, GUI_UI_ICON_MINIMAP_MARK_SHOVEL_H); break;
		case MAPMARK_SWORD: renderer->drawPicture(GUI_UI_IMAGE, GUI_UI_ICON_MINIMAP_MARK_SWORD_X, GUI_UI_ICON_MINIMAP_MARK_SWORD_Y, x, y, GUI_UI_ICON_MINIMAP_MARK_SWORD_W, GUI_UI_ICON_MINIMAP_MARK_SWORD_H); break;
		case MAPMARK_FLAG: renderer->drawPicture(GUI_UI_IMAGE, GUI_UI_ICON_MINIMAP_MARK_FLAG_X, GUI_UI_ICON_MINIMAP_MARK_FLAG_Y, x, y, GUI_UI_ICON_MINIMAP_MARK_FLAG_W, GUI_UI_ICON_MINIMAP_MARK_FLAG_H); break;
		case MAPMARK_LOCK: renderer->drawPicture(GUI_UI_IMAGE, GUI_UI_ICON_MINIMAP_MARK_LOCK_X, GUI_UI_ICON_MINIMAP_MARK_LOCK_Y, x, y, GUI_UI_ICON_MINIMAP_MARK_LOCK_W, GUI_UI_ICON_MINIMAP_MARK_LOCK_H); break;
		case MAPMARK_BAG: renderer->drawPicture(GUI_UI_IMAGE, GUI_UI_ICON_MINIMAP_MARK_BAG_X, GUI_UI_ICON_MINIMAP_MARK_BAG_Y, x, y, GUI_UI_ICON_MINIMAP_MARK_BAG_W, GUI_UI_ICON_MINIMAP_MARK_BAG_H); break;
		case MAPMARK_SKULL: renderer->drawPicture(GUI_UI_IMAGE, GUI_UI_ICON_MINIMAP_MARK_SKULL_X, GUI_UI_ICON_MINIMAP_MARK_SKULL_Y, x, y, GUI_UI_ICON_MINIMAP_MARK_SKULL_W, GUI_UI_ICON_MINIMAP_MARK_SKULL_H); break;
		case MAPMARK_DOLLAR: renderer->drawPicture(GUI_UI_IMAGE, GUI_UI_ICON_MINIMAP_MARK_DOLLAR_X, GUI_UI_ICON_MINIMAP_MARK_DOLLAR_Y, x, y, GUI_UI_ICON_MINIMAP_MARK_DOLLAR_W, GUI_UI_ICON_MINIMAP_MARK_DOLLAR_H); break;
		case MAPMARK_REDSOUTH: renderer->drawPicture(GUI_UI_IMAGE, GUI_UI_ICON_MINIMAP_MARK_REDSOUTH_X, GUI_UI_ICON_MINIMAP_MARK_REDSOUTH_Y, x, y, GUI_UI_ICON_MINIMAP_MARK_REDSOUTH_W, GUI_UI_ICON_MINIMAP_MARK_REDSOUTH_H); break;
		case MAPMARK_REDWEST: renderer->drawPicture(GUI_UI_IMAGE, GUI_UI_ICON_MINIMAP_MARK_REDWEST_X, GUI_UI_ICON_MINIMAP_MARK_REDWEST_Y, x, y, GUI_UI_ICON_MINIMAP_MARK_REDWEST_W, GUI_UI_ICON_MINIMAP_MARK_REDWEST_H); break;
		case MAPMARK_GREENSOUTH: renderer->drawPicture(GUI_UI_IMAGE, GUI_UI_ICON_MINIMAP_MARK_GREENSOUTH_X, GUI_UI_ICON_MINIMAP_MARK_GREENSOUTH_Y, x, y, GUI_UI_ICON_MINIMAP_MARK_GREENSOUTH_W, GUI_UI_ICON_MINIMAP_MARK_GREENSOUTH_H); break;
		default: break;
	}
}

void AutomapArea::renderMarks(Sint32 zoom, Sint32 cx, Sint32 cy, Sint32 x, Sint32 y, Sint32 w, Sint32 h)
{
	// A mark is drawn (11 x 11, centred on its square) when its square is in view, as in the original
	for(std::vector<MapMark>::iterator it = m_marks.begin(), end = m_marks.end(); it != end; ++it)
	{
		MapMark& mark = (*it);
		Sint32 px = automapPixel(mark.x, cx, zoom, w / 2);
		Sint32 py = automapPixel(mark.y, cy, zoom, h / 2);
		if(px < 0 || px >= w || py < 0 || py >= h)
			continue;

		renderMark(mark.type, x + px - 5, y + py - 5);
	}
}

void AutomapArea::setMapMark(Uint16 x, Uint16 y, Uint8 type, const std::string& description, bool remove)
{
	for(std::vector<MapMark>::iterator it = m_marks.begin(), end = m_marks.end(); it != end; ++it)
	{
		MapMark& mark = (*it);
		if(mark.x == x && mark.y == y)
		{
			if(remove)
				m_marks.erase(it);
			else
			{
				mark.type = type;
				mark.text = description;
			}
			return;
		}
	}
	if(!remove)
	{
		//Didn't find any mark so let's create one
		m_marks.emplace_back(x, y, type, description);
	}
}

void AutomapArea::setTileDetail(Uint16 x, Uint16 y, Uint8 color, Uint8 speed)
{
	x &= 0xFF;
	y &= 0xFF;
	m_speed[x][y] = speed;

	Uint8 c = m_color[x][y];
	if(c != color)
	{
		m_color[x][y] = color;
		m_recreate = true;
	}
}

bool AutomapArea::load()
{
	SDL_RWops* areafile = SDL_RWFromFile(m_fileName.c_str(), "rb");
	if(!areafile)
	{
		SDL_memset(m_color, 0, sizeof(m_color));
		SDL_memset(m_speed, 250, sizeof(m_speed));
		return false;
	}
	
	SDL_RWseek(areafile, 0, RW_SEEK_END);
	size_t fileSize = SDL_static_cast(size_t, SDL_RWtell(areafile));
	SDL_RWseek(areafile, 0, RW_SEEK_SET);

	SDL_RWread(areafile, m_color, 1, sizeof(m_color));
	SDL_RWread(areafile, m_speed, 1, sizeof(m_speed));
	if(fileSize > SDL_static_cast(size_t, SDL_RWtell(areafile)))
	{
		Uint32 marks = SDL_ReadLE32(areafile);
		for(Uint32 i = 0; i < marks; ++i)
		{
			Uint32 x = SDL_ReadLE32(areafile);
			Uint32 y = SDL_ReadLE32(areafile);
			Uint32 type = SDL_ReadLE32(areafile);
			const std::string description = SDL_ReadLEString(areafile);
			m_marks.emplace_back(SDL_static_cast(Uint16, x), SDL_static_cast(Uint16, y), SDL_static_cast(Uint8, type), description);
		}
	}

	m_recreate = true;
	SDL_RWclose(areafile);
	return true;
}

bool AutomapArea::save()
{
	SDL_RWops* areafile = SDL_RWFromFile(m_fileName.c_str(), "wb");
	if(!areafile)
		return false;

	SDL_RWwrite(areafile, m_color, 1, 256 * 256);
	SDL_RWwrite(areafile, m_speed, 1, 256 * 256);

	SDL_WriteLE32(areafile, SDL_static_cast(Uint32, m_marks.size()));
	for(std::vector<MapMark>::iterator it = m_marks.begin(), end = m_marks.end(); it != end; ++it)
	{
		MapMark& mark = (*it);
		SDL_WriteLE32(areafile, SDL_static_cast(Uint32, mark.x));
		SDL_WriteLE32(areafile, SDL_static_cast(Uint32, mark.y));
		SDL_WriteLE32(areafile, SDL_static_cast(Uint32, mark.type));
		SDL_WriteLEString(areafile, mark.text);
	}

	SDL_RWclose(areafile);
	return true;
}

Automap::Automap()
{
	m_zoom = 2; // 1 pixel per square, the original's starting zoom
	m_currentArea = 0;
	m_centerPosition = Position(0, 0, 7);
	m_position = Position(0, 0, 7);

	cachedAreas.reserve(4);
}

AutomapArea* Automap::getArea(Uint16 x, Uint16 y, Uint8 z)
{
	Uint32 posindex = ((z & 0xFF) | ((y & 0xFF00) << 8) | ((x & 0xFF00) << 16));
	AutomapAreas::iterator it = m_areas.find(posindex);
	if(it != m_areas.end())
		return &it->second;
	else
	{
		if(m_areas.size() == AUTOMAP_MAXTILES)//Probably never happen but let's just prevent massive memory usage
			m_areas.clear();

		auto res = m_areas.emplace(std::piecewise_construct, std::forward_as_tuple(posindex), std::forward_as_tuple(x, y, z, m_currentArea++));
		return &res.first->second;
	}
}

void Automap::setCentralPosition(const Position& pos)
{
	m_centerPosition = pos;
	m_position = Position(pos.x, pos.y, pos.z);
}

// The view's centre square. At the farthest zoom (two squares per pixel) the original keeps it on an
// even square, so every pixel shows the same squares while the view moves
void Automap::getViewCentre(Sint32& cx, Sint32& cy)
{
	cx = SDL_static_cast(Sint32, m_position.x);
	cy = SDL_static_cast(Sint32, m_position.y);
	if(m_zoom == 1)
	{
		cx = cx / 2 * 2;
		cy = cy / 2 * 2;
	}
}

// Every 256 x 256 area that touches the view, optionally drawn. A square wider than one pixel is
// drawn around its pixel (zoom / 4 pixels to the left and up), as in the original
void Automap::cacheAreas(Sint32 cx, Sint32 cy, Sint32 w, Sint32 h, Sint32 x, Sint32 y, bool draw)
{
	cachedAreas.clear();

	const Sint32 zoom = m_zoom;
	const Sint32 shift = zoom / 4;
	const Sint32 x1 = UTIL_max<Sint32>(0, cx - w / zoom - 1);
	const Sint32 y1 = UTIL_max<Sint32>(0, cy - h / zoom - 1);
	const Sint32 x2 = UTIL_min<Sint32>(0xFFFF, cx + w / zoom + 1);
	const Sint32 y2 = UTIL_min<Sint32>(0xFFFF, cy + h / zoom + 1);
	const Sint32 areaPixels = 256 * zoom / 2;
	for(Sint32 ax = (x1 & ~0xFF); ax <= x2; ax += 256)
	{
		for(Sint32 ay = (y1 & ~0xFF); ay <= y2; ay += 256)
		{
			if(ax > 64768 || ay > 64768)
				continue;

			AutomapArea* area = getArea(SDL_static_cast(Uint16, ax), SDL_static_cast(Uint16, ay), m_position.z);
			if(!area)
				continue;

			if(draw)
			{
				Sint32 destx = x + automapPixel(ax, cx, zoom, w / 2) - shift;
				Sint32 desty = y + automapPixel(ay, cy, zoom, h / 2) - shift;
				area->render(destx, desty, areaPixels, areaPixels, 0, 0, 256, 256);
			}
			cachedAreas.push_back(area);
		}
	}
}

Position Automap::getMapDetail(Sint32 x, Sint32 y, Sint32 w, Sint32 h, MapMark*& mark)
{
	mark = NULL;

	Sint32 cx, cy;
	getViewCentre(cx, cy);
	cacheAreas(cx, cy, w, h, 0, 0, false);

	// The clicked square, worked out as in the original
	Position clickPosition = Position(SDL_static_cast(Uint16, ((x - w / 2) * 2) / m_zoom + cx), SDL_static_cast(Uint16, ((y - h / 2) * 2) / m_zoom + cy), m_position.z);
	for(std::vector<AutomapArea*>::iterator it = cachedAreas.begin(), end = cachedAreas.end(); it != end; ++it)
	{
		mark = (*it)->getMark(m_zoom, cx, cy, w, h, x, y);
		if(mark)
			return clickPosition;
	}
	return clickPosition;
}

void Automap::setMapMark(Uint16 x, Uint16 y, Uint8 z, Uint8 type, const std::string& description, bool remove)
{
	AutomapArea* area = getArea(x, y, z);
	if(area)
		area->setMapMark(x, y, type, description, remove);
}

void Automap::setTileDetail(Uint16 x, Uint16 y, Uint8 z, Uint8 color, Uint8 speed)
{
	AutomapArea* area = getArea(x, y, z);
	if(area)
		area->setTileDetail(x, y, color, speed);
}

void Automap::render(Sint32 x, Sint32 y, Sint32 w, Sint32 h)
{
	const Sint32 zoom = m_zoom;
	auto& renderer = g_engine.getRender();
	renderer->setClipRect(x, y, w, h);

	Sint32 cx, cy;
	getViewCentre(cx, cy);
	cacheAreas(cx, cy, w, h, x, y, true);

	//mark where the player is: a white cross on the player's square, as in the original a small
	//plus (3 pixels, 1 thick) at 1/2 and 1 pixel per square and a 6-pixel cross 2 thick when closer
	if(m_centerPosition.z == m_position.z)
	{
		Sint32 px = automapPixel(SDL_static_cast(Sint32, m_centerPosition.x), cx, zoom, w / 2);
		Sint32 py = automapPixel(SDL_static_cast(Sint32, m_centerPosition.y), cy, zoom, h / 2);
		if(px >= 0 && px < w && py >= 0 && py < h)
		{
			px += x;
			py += y;
			if(zoom < 3)
			{
				renderer->fillRectangle(px - 1, py, 3, 1, 255, 255, 255, 255);
				renderer->fillRectangle(px, py - 1, 1, 3, 255, 255, 255, 255);
			}
			else
			{
				renderer->fillRectangle(px - 3, py - 1, 6, 2, 255, 255, 255, 255);
				renderer->fillRectangle(px - 1, py - 3, 2, 6, 255, 255, 255, 255);
			}
		}
	}
	for(std::vector<AutomapArea*>::iterator it = cachedAreas.begin(), end = cachedAreas.end(); it != end; ++it)
		(*it)->renderMarks(zoom, cx, cy, x, y, w, h);
	renderer->disableClipRect();
}

Uint8 Automap::getColor(const Position& pos)
{
	AutomapArea* area = getArea(pos.x, pos.y, pos.z);
	if(area)
		return area->getColor(pos.x, pos.y);
	return 0;
}

Uint8 Automap::getSpeed(const Position& pos)
{
	AutomapArea* area = getArea(pos.x, pos.y, pos.z);
	if(area)
		return area->getSpeed(pos.x, pos.y);
	return 0;
}

void Automap::setZoom(Sint32 zoom)
{
	// The original's zoom values; anything else (nothing saved yet) starts at 1 pixel per square
	if(zoom != 1 && zoom != 2 && zoom != 4 && zoom != 8)
		zoom = 2;
	m_zoom = zoom;
}

void Automap::zoomOut()
{
	if(m_zoom > 1)
		m_zoom /= 2;
}

void Automap::zoomIn()
{
	if(m_zoom < 8)
		m_zoom *= 2;
}
