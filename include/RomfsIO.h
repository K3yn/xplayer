#pragma once
#include <stdio.h>
#include <stdint.h>

int readRomfs(void* opaque, uint8_t* buffer, int bufferSize);
int64_t seekRomfs(void* opaque, int64_t offset, int whence);