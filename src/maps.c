// maps.c - the maps, in campaign order (levels 1-10 Outskirts, 11-17 National Park, 18-24 Japan, 25-30 Asylum)
#include "world.h"
extern const MapDef MAP_OUTSKIRTS, MAP_PARK, MAP_JAPAN, MAP_ASYLUM;
const MapDef *const MAPS[] = { &MAP_OUTSKIRTS, &MAP_PARK, &MAP_JAPAN, &MAP_ASYLUM };
const int MAP_COUNT = sizeof MAPS / sizeof MAPS[0];
