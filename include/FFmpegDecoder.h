#pragma once

#include "MediaPlayer.h"
#include "DebugOverlay.h"
#include <string>

// Comprueba la existencia y validez del archivo de vídeo en la SD
bool checkVideoFile(DebugInfo& debug, const std::string& path);

// Inicializa el contenedor FFmpeg, detecta los flujos, abre los decodificadores y prepara texturas/buffers
bool initializeDecoder(PlayerResources& p, DebugInfo& debug, const std::string& path);

// Detecta automáticamente las pistas de audio y subtítulos disponibles
void detectMediaTracks(PlayerResources& p);

// Crea un decodificador y remuestreador para una pista de audio específica
bool createAudioTrackDecoder(PlayerResources& p, int streamIndex,
                             AVCodecContext** decoderOut, SwrContext** swrOut,
                             DebugInfo& debug);

// Crea un decodificador para una pista de subtítulos específica
bool createSubtitleTrackDecoder(PlayerResources& p, int streamIndex,
                                AVCodecContext** decoderOut, DebugInfo& debug);