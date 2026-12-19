
#pragma once

#include <string>

extern "C" {
#include <mpv/client.h>
}

// Actualiza el texto del subtítulo que MPV está mostrando.
void updateSubtitleDisplay(mpv_handle* mpv);

// Limpia el texto almacenado.
void clearSubtitleDisplay();

// Texto limpio del subtítulo visible.
const std::string& getSubtitleRawText();

// Texto ASS del subtítulo visible, con sus etiquetas.
const std::string& getSubtitleRawAss();

