#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

enum { MAP_SIDE=32 };
typedef struct {
    const int32_t *x,*y,*values;
    size_t nx,ny,count;
} calibration_map;

// Axes increase. Row zero corresponds to the lowest Y, unlike a screen grid.
bool map_lookup(const calibration_map *map,int32_t x,int32_t y,int32_t *out);
uint32_t core_check(void);
