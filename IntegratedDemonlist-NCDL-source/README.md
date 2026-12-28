# Integrated NCDL

A Geode mod fork adapting Integrated Demonlist to display the **Nine Circles Demonlist (NCDL)** for classic levels, while retaining the original Pemonlist integration for platformer levels.

## Features

- A button in the level search screen that opens the NCDL / Pemonlist browser.
- Search levels by name.
- Page navigation.
- Switch between the Nine Circles Demonlist (classic levels) and Pemonlist (platformer levels).
- Display a level's NCDL or Pemonlist position in level browser cells when that list's data has been loaded.
- The original AREDL pack browser button is removed because this fork no longer presents AREDL as its main list.

## NCDL API integration

The mod requests the NCDL API's `/basic_list` endpoint and falls back to `/list`. The response parser accepts common field aliases for the Geometry Dash level ID, rank, and level name. The public API response schema has not been verified against a live API response in this build environment, so the first in-game load is the important compatibility test. If the API uses different field names or a different response wrapper, the parser in `src/IntegratedDemonlist.cpp` will need a small adjustment.

API: https://api.ninecirclesdemonlist.com/

## Building

This is the **source project**, not a compiled `.geode` file. Build it with the Geode SDK matching Geometry Dash 2.2 / Geode 6.1, with `GEODE_SDK` set, then use the normal CMake build process for Geode mods.

## Credits

Original Integrated Demonlist by [hiimjasmine00](https://github.com/hiimjasmine00/IntegratedDemonlist). This fork retains the original project structure and MIT license.
