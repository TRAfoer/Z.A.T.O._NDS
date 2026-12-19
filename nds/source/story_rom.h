#ifndef ZATO_STORY_ROM_H
#define ZATO_STORY_ROM_H
#include <stdbool.h>
bool story_needs_search(int argc,char **argv);
const char *story_find_rom(char out[512]);
#endif
