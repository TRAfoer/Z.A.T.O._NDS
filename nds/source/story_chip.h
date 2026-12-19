#ifndef ZATO_STORY_CHIP_H
#define ZATO_STORY_CHIP_H
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
bool story_chip_probe(void);
bool story_chip_read(uint32_t offset,void *dst,size_t n);
bool story_chip_write(uint32_t offset,const void *src,size_t n);
const char *story_chip_reason(void);
#endif
